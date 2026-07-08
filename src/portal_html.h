#pragma once

// %LIST% wird serverseitig durch Meldung + Account-Liste ersetzt.
static const char PORTAL_HTML[] = R"html(<!doctype html>
<meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<title>2fa-dial Setup</title>
<style>
body{font-family:sans-serif;max-width:32rem;margin:2rem auto;padding:0 1rem}
textarea,input{width:100%;box-sizing:border-box;margin:.3rem 0}
button{margin:.3rem 0}
</style>
<h1>2fa-dial</h1>
<h2>Accounts</h2>
%LIST%
<h3>otpauth-URIs hinzuf&uuml;gen (eine pro Zeile)</h3>
<form method=post action=/add>
<textarea name=uris rows=4 placeholder="otpauth://totp/..."></textarea>
<button>Importieren</button>
</form>
<h3>Aegis-Export importieren (unverschl&uuml;sselt, .json)</h3>
<form method=post action=/aegis id=af>
<input type=file id=f accept=.json>
<textarea name=json id=j hidden></textarea>
<button>Importieren</button>
</form>
<script>
af.onsubmit = e => {
  if (!f.files[0]) { e.preventDefault(); return; }
  if (!j.value) { e.preventDefault(); f.files[0].text().then(t => { j.value = t; af.submit(); }); }
};
</script>
<h2>WLAN (f&uuml;r die Uhrzeit per NTP)</h2>
<form method=post action=/wifi>
<input name=ssid placeholder=SSID>
<input name=pass type=password placeholder=Passwort>
<button>Speichern</button>
</form>
)html";
