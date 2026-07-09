#pragma once

// GENERIERT aus web/portal-hint.html via web/build-portal.mjs - nicht von Hand editieren.
static const char SETUP_HINT_HTML[] = R"html(
<!doctype html>
<meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<title>2fa-dial Setup</title>
<style>
html,body{margin:0;background:#0c0e13}
body{min-height:100vh;display:flex;align-items:center;justify-content:center;padding:24px;color:#e7eaf2;font-family:system-ui,-apple-system,'Segoe UI',Roboto,sans-serif;-webkit-font-smoothing:antialiased;text-align:center}
.box{max-width:360px;display:flex;flex-direction:column;align-items:center;gap:16px}
.dial{position:relative;width:88px;height:88px}
.dial svg{display:block;transform:rotate(-90deg)}
.dial .lbl{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center}
.dial h1{margin:0;font-size:20px;font-weight:700;letter-spacing:-.02em;line-height:1}
.dial .sub{font-size:12px;font-weight:600;letter-spacing:.14em;color:#3ddc97;line-height:1.4}
h2{margin:0;font-size:18px;font-weight:650}
p{margin:0;font-size:14px;color:#8b93a7;line-height:1.55}
.url{margin-top:2px;background:#141824;border:1px solid #232a3a;border-radius:10px;padding:12px 16px;font-size:16px;font-weight:650;color:#3ddc97;font-family:ui-monospace,'SF Mono',Menlo,Consolas,monospace}
</style>
<div class=box>
  <div class=dial>
    <svg width=88 height=88 viewBox="0 0 108 108">
      <circle cx=54 cy=54 r=48 fill="#0b0e15" stroke="#232a3a" stroke-width=5></circle>
      <circle cx=54 cy=54 r=48 fill=none stroke="#3ddc97" stroke-width=5 stroke-linecap=round stroke-dasharray=301.6 stroke-dashoffset=75></circle>
    </svg>
    <div class=lbl><h1>2fa</h1><div class=sub>dial</div></div>
  </div>
  <h2>2fa-dial einrichten</h2>
  <p>&Ouml;ffne diese Adresse im Browser (Safari/Chrome):</p>
  <div class=url>http://192.168.4.1</div>
  <p>Dieses Setup-Fenster kann keine Datei-Uploads &ndash; darum im richtigen Browser &ouml;ffnen.</p>
</div>
)html";
