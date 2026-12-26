// SmallTV portal: upload programs, pick one to run
#include "portal.h"

#define VERSION "0.3"
File upload;
bool uploadOk = false;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>SmallTV</title>
<style>
:root{color-scheme:light dark}
body{font:16px system-ui;max-width:420px;margin:24px auto;padding:0 16px}
h1{font-size:22px;margin-bottom:0}small{opacity:.6}
.card{border:1px solid #8884;border-radius:12px;padding:12px 16px;margin:12px 0}
.row{display:flex;align-items:center;gap:8px;padding:6px 0}.row span{flex:1}
button{padding:6px 14px;border-radius:8px;border:1px solid #8886;cursor:pointer}
</style>
<h1>SmallTV</h1><small>Firmware version 0.3</small>
<div class=card><b>Programs</b><div id=list></div><small id=free></small></div>
<div class=card><b>Upload program</b><p><input id=file type=file accept=".bin,.gz"> <button id=up>Upload</button></div>
<p><a href=/update>Update portal firmware</a>
<script>
const $=id=>document.getElementById(id);
const el=(t,p)=>Object.assign(document.createElement(t),p);
async function load(){
  const d=await (await fetch('/api')).json();
  $('free').textContent=d.free+' KB free';
  $('list').replaceChildren(...d.programs.map(p=>{
    const row=el('div',{className:'row'});
    const run=el('button',{textContent:'Run'}),del=el('button',{textContent:'Delete'});
    run.onclick=async()=>{
      if(!confirm('Run '+p+'?'))return;
      const r=await fetch('/run?p='+p);
      document.body.textContent=await r.text();
      if(r.ok)setTimeout(()=>location.reload(),20000);
    };
    del.onclick=()=>confirm('Delete '+p+'?')&&fetch('/delete?p='+p).then(load);
    row.append(el('span',{textContent:p}),run,del);
    return row;
  }));
  if(!d.programs.length)$('list').textContent='Nothing uploaded yet';
}
$('up').onclick=async()=>{
  const f=$('file').files[0];
  if(!f)return;
  const body=new FormData();body.append('f',f);
  $('up').textContent='Uploading...';
  const r=await fetch('/upload',{method:'POST',body});
  $('up').textContent='Upload';
  if(!r.ok)alert(await r.text());
  load();
};
load();
</script>)HTML";

String cleanName(String n) {
  n.toLowerCase();
  int dot = n.indexOf('.');
  if (dot >= 0) n = n.substring(0, dot);
  String out = "";
  for (unsigned i = 0; i < n.length() && out.length() < 20; i++)
    if (isalnum(n[i]) || n[i] == '-' || n[i] == '_') out += n[i];
  return out;
}

// keep a copy of this portal so programs can switch back to it
void savePortal() {
  String md5 = ESP.getSketchMD5();
  File m = LittleFS.open("/portal.md5", "r");
  if (m && m.readString() == md5 && LittleFS.exists("/portal.bin")) return;
  if (m) m.close();
  File out = LittleFS.open("/portal.bin", "w");
  uint32_t size = ESP.getSketchSize();
  alignas(4) static uint8_t buf[512];
  for (uint32_t at = 0; at < size; at += sizeof(buf)) {
    size_t len = min((uint32_t)sizeof(buf), size - at);
    ESP.flashRead(at, (uint32_t*)buf, len);
    if (out.write(buf, len) != len) return;      // out of space
    yield();
  }
  out.close();
  m = LittleFS.open("/portal.md5", "w");
  m.print(md5);
}

void setup() {
  startScreen();
  LittleFS.begin();
  savePortal();
  startNetwork("SmallTV-Portal");

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(5); tft.setCursor(30, 60);  tft.print("PORTAL");
  tft.setTextSize(2); tft.setCursor(18, 130); tft.print("Firmware version " VERSION);
  tft.setCursor(18, 170); tft.print(myIP());

  server.on("/", []() { if (auth()) server.send_P(200, "text/html", PAGE); });

  server.on("/api", []() {
    if (!auth()) return;
    String list = "";
    Dir d = LittleFS.openDir("/p");
    while (d.next()) list += String(list.length() ? "," : "") + "\"" + d.fileName() + "\"";
    FSInfo info;
    LittleFS.info(info);
    server.send(200, "application/json", "{\"free\":" + String((info.totalBytes - info.usedBytes) / 1024) +
                ",\"programs\":[" + list + "]}");
  });

  server.on("/run", []() {
    if (!auth()) return;
    if (!install("/p/" + cleanName(server.arg("p")))) return server.send(500, "text/plain", "Could not install that file");
    server.send(200, "text/plain", "Installing, restarting...");
    delay(500);
    ESP.restart();
  });

  server.on("/delete", []() {
    if (!auth()) return;
    LittleFS.remove("/p/" + cleanName(server.arg("p")));
    server.send(200);
  });

  server.on("/upload", HTTP_POST, []() {
    if (!auth()) return;
    if (uploadOk) server.send(200);
    else server.send(400, "text/plain", "Failed: needs a .bin or .bin.gz and enough free space");
  }, []() {
    if (!server.authenticate(UPDATE_USER, UPDATE_PASS)) return;
    HTTPUpload& u = server.upload();
    static String path;
    if (u.status == UPLOAD_FILE_START) {
      String n = cleanName(u.filename);
      path = "/p/" + n;
      uploadOk = n.length() > 0;
      if (uploadOk) upload = LittleFS.open(path, "w");
    } else if (u.status == UPLOAD_FILE_WRITE) {
      if (u.totalSize == 0 && u.buf[0] != 0xE9 && u.buf[0] != 0x1F) uploadOk = false;
      if (uploadOk && upload.write(u.buf, u.currentSize) != u.currentSize) uploadOk = false;
    } else {
      if (u.status == UPLOAD_FILE_ABORTED) uploadOk = false;
      if (upload) upload.close();
      if (!uploadOk) LittleFS.remove(path);
    }
  });
  server.begin();
}

void loop() { server.handleClient(); }
