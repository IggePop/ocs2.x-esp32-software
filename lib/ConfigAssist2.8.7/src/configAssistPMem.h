// Minimal application config dictionary
const char* CA_DEFAULT_DICT_JSON PROGMEM = R"=====(
Wifi settings:
  - st_ssid:
      label: Name for WLAN
      default:
  - st_pass:
      label: Password for WLAN
      default:
  - host_name:
      label: >-
        Host name to use for MDNS and AP
        {mac} will be replaced with device's mac id
      default: configAssist_{mac}
)=====";
// Template for message page
PROGMEM const char CONFIGASSIST_HTML_START[] = R"=====(
<!DOCTYPE HTML>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta http-equiv="Cache-Control" content="no-cache, no-store, must-revalidate" />
  <meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no"/>
  <link rel="shortcut icon" href="data:" />
  <title>{title}</title>
</head>
)=====";

// Template for message page
PROGMEM const char CONFIGASSIST_HTML_MESSAGE[] = R"=====(
  <script>
  document.addEventListener('DOMContentLoaded', function (event) {
      setTimeout(function() {
                location.href = '{url}';
            }, {refresh});

      if({reboot}){
        const baseHost = document.location.origin;
        const url = baseHost + "/cfg?_RBT_CONFIRM=1";
        try{
          console.log('Restarting')
          const response = fetch(encodeURI(url));
        } catch (e) {
          console.log(e)
        }
      }
  });
  </script>
</head>
<body>
<div style="text-align:center;"><h3>{msg}</h3></div>
</body></html>
)=====";

// Template for uploading a file
PROGMEM const char CONFIGASSIST_HTML_UPLOAD[] = R"=====(
<body>
<div style="text-align:center;"><h3>Select a config file to upload to the device</h3></div>
<div style="text-align:center;">
  <form action='/fupl' method='post' enctype='multipart/form-data'>
  <input class='buttons' type='file' name='fupload' id='fupload' value=''><br>
  <br><button class='buttons' type='submit'>Upload File</button><br><br>
  [&nbsp;<a href='/cfg'>Back</a>&nbsp;]<br><br>
</div>
</body>
</html>
)=====";
#if (CA_USE_OTAUPLOAD)
// Template for uploading a ota file
const char* CONFIGASSIST_HTML_OTAUPLOAD = R"=====(
<script>
  const port = !window.location.port ? "80" : window.location.port;
  const otaServer = 'http://' + document.location.hostname + ':' + port;
  const $ = document.querySelector.bind(document);

  // Size of the app partitions (default partition table)
  const maxFirmwareSize = 0x140000;

  async function uploadFile() {
    // submit file for uploading
    let file = $("#fupload").files[0];
    if (!file) return;
    // Check the file before uploading it: an application image starts with 0xE9 and fits into the app partition.
    // The complete image (..._latest.bin, flashed at 0x0) does not.
    // An application image also contains the app description (magic 0xABCD5432) at offset 32, the bootloader does not
    const head = new Uint8Array(await file.slice(0, 36).arrayBuffer());
    const isApp = head.length == 36 && head[0] == 0xE9 && head[32] == 0x32 && head[33] == 0x54 && head[34] == 0xCD && head[35] == 0xAB;
    if (!isApp || file.size > maxFirmwareSize) {
      $("#upl_status").className = "err";
      $("#upl_status").innerHTML = "This is not an application image. Upload the file <b>..._update_app_0x10000.bin</b>, " +
        "not the complete image (..._latest.bin).";
      $("#fupload").value = "";
      return;
    }
    let formdata = new FormData();
    formdata.append("fupload", file);
    let ajax = new XMLHttpRequest();
    ajax.upload.addEventListener("progress", progressHandler, false);
    ajax.addEventListener("load", completeHandler, false);
    ajax.addEventListener("error", errorHandler, false);
    ajax.addEventListener("abort", abortHandler, false);
    ajax.open("POST", otaServer + '/fupl?ota=1');
    ajax.send(formdata);
  }

  function progressHandler(event) {
    $("#bytes_uploaded").innerHTML = "Uploaded " + event.loaded + " of " + event.total + " bytes";
    let percent = (event.loaded / event.total) * 100;
    $("#progressBar").value = Math.round(percent);
    $("#upl_status").className = "";
    $("#upl_status").innerHTML = Math.round(percent) + "% transferred";
    if (event.loaded  == event.total) $("#upl_status").innerHTML = 'Uploaded, wait for completion result';
  }

  function completeHandler(event) {
    // Show only the message of the response page, the device restarts itself after a successful update
    const doc = new DOMParser().parseFromString(event.target.responseText, "text/html");
    const msg = doc.querySelector("h3");
    $("#upl_status").innerHTML = msg ? msg.innerHTML : event.target.responseText;
    const ok = event.target.responseText.includes("successful");
    $("#upl_status").className = ok ? "ok" : "err";
    if (ok) {
      setTimeout(()=> { location.href = document.location.origin + "/cfg"; }, 10000);
    }
  }

  function errorHandler(event) {
    $("#upl_status").innerHTML = "Upload Failed";
  }

  function abortHandler(event) {
    $("#upl_status").innerHTML = "Upload Aborted";
  }
</script>
<body>
<div class="topbar"><div class="topbar-in"><h2>{host_name}</h2></div></div>
<div class="container">
  <div class="card">
    <div class="card-header static"><h3>Firmware-Update</h3></div>
    <div class="ota-body">
      <p class="ota-hint">Select the file <b>..._update_app_0x10000.bin</b>. The upload starts right away,
        the configuration is kept and the device restarts after a successful update.</p>
      <form id="upload_form" enctype="multipart/form-data" method="post">
        <input type="file" name='fupload' id='fupload' accept=".bin" onchange="uploadFile()">
        <progress id="progressBar" value="0" max="100"></progress>
        <div id="upl_status"></div>
        <p id="bytes_uploaded"></p>
      </form>
      <button type="button" onClick="window.location.href = '/cfg'">Back</button>
    </div>
  </div>
</div>
</body>
</html>
)=====";
#endif

#if (CA_USE_FIMRMCHECK)
// Template for checking firmware
PROGMEM const char CONFIGASSIST_HTML_FIRMW_CHECK[] = R"=====(
<script>
  const port = !window.location.port ? "80" : window.location.port;
  const otaServer = 'http://' + document.location.hostname + ':' + port;
  const $ = document.querySelector.bind(document);
  var otaUrl = "";

  async function uploadFileFromUrl() {
    // submit file for uploading
    if(otaUrl == "" ) return;
    fetch(otaUrl)
        .then(r => r.blob())
        .then(r => {
            console.log(r)
            var filename = otaUrl.replace(/^.*[\\/]/, '')
            let file = r;
            let formdata = new FormData();
            formdata.append("filename", filename);
            formdata.append("fupload", file);

            let ajax = new XMLHttpRequest();
            ajax.upload.addEventListener("progress", progressHandler, false);
            ajax.addEventListener("load", completeHandler, false);
            ajax.addEventListener("error", errorHandler, false);
            ajax.addEventListener("abort", abortHandler, false);
            ajax.open("POST", otaServer + '/fupl?ota=1');
            ajax.send(formdata);
        })

  }

  function progressHandler(event) {
    $("#bytes_uploaded").innerHTML = "Uploaded " + event.loaded + " of " + event.total + " bytes";
    let percent = (event.loaded / event.total) * 100;
    $("#progressBar").value = Math.round(percent);
    $("#upl_status").innerHTML = Math.round(percent) + "% transferred";
    if (event.loaded  == event.total) $("#upl_status").innerHTML = 'Uploaded, wait for completion result';
  }

  function completeHandler(event) {
    $("#upl_status").innerHTML = event.target.responseText;
    const url = document.location.origin + "/cfg?_RBT_CONFIRM=1";
    setTimeout(()=> {
      try{
        console.log('Restarting')
        const response = fetch(encodeURI(url));
      } catch (e) {
        console.log(e)
      }
    }
    ,500);

    setTimeout(()=> {
      location.href =  document.location.origin + "/cfg";
    }
    ,8000);

  }

  function errorHandler(event) {
    $("#upl_status").innerHTML = "Upload Failed";
  }

  function abortHandler(event) {
    $("#upl_status").innerHTML = "Upload Aborted";
  }

  function checKFirmware(url){
    if(url==""){
      $("#firmwareInfo").innerHTML += "No firmware OTA url defined in configs"
      return;
    }
    fetch(url).then((r) => {
        if (r.ok) {
            return r.json();
        }else if(r.status = 404){
            $("#firmwareInfo").innerHTML = "No firmware info file found!"
            $("#firmwareLink").innerHTML = "Url: " + url;
        }else{
            console.log(r.statusText);
        }
    })
    .then(r => {
      console.log(r)
      if(r=="") return;

      otaUrl = r.url;
      var filename = r.url.replace(/^.*[\\/]/, '')
      if(r.ver!="" && $("#fwv").innerHTML != r.ver){
        $("#firmwareInfo").innerHTML = "New firmware version found: <font style='color: blue;'>" + r.ver +"</font>"
        $("#firmwareLink").innerHTML += "File: " + "<font style='color: blue;'>" + filename + "</font>"
        $("#firmwareDescr").innerHTML += r.descr + ""
        $("#upgrade").style.display = "";
        $("#progressBar").style.display = "";
      }else{
        $("#firmwareInfo").innerHTML = "You have the latest firmware version"
        $("#upgrade").style.display = "";
        $("#progressBar").style.display = "none";
      }
    })
    .catch(e => {
      console.log('Url error', e)
    })
  }
// Firmware check
checKFirmware("{FIRMWARE_URL}")
</script>
<body>
  <div style="text-align:center;">
    <h3>Your current firmware version is: <span style="color: gray;" id="fwv">{FIRMWARE_VERSION}</span></b></h3>
  </div>
  <div style="text-align:center;">
      <h3 id="firmwareInfo"></h3>
      <h4 id="firmwareLink"></h4>
      <h4 id="firmwareDescr"></h4>
      <button style="display:none;" name='fupload' id='upgrade' onclick="uploadFileFromUrl()">Upgrade firmware</button>
      <br><br>
      <progress id="progressBar" style="display:none;" value="0" max="100" style="width:300px; height:25px;"></progress>
      <h4 id="upl_status"></h4>
      <p id="bytes_uploaded"></p>
      <br>
      [&nbsp;<a href='/cfg'>Back</a>&nbsp;]<br><br>
  </div>
</body>
</html>
)=====";
#endif

// Template for header, begin of the config form
// Look like the ESP32 panel webinterface: small corners, strong contrast, light/dark mode from the device setting,
// one row per setting, each section is one block, section navigation directly below the title bar.
PROGMEM const char CONFIGASSIST_HTML_CSS[] =R"=====(
<style>
:root{--bg:#dde3ea;--surface:#fff;--text:#0f172a;--muted:#475569;--border:#b8c2cf;--input:#fff;--accent:#1d4ed8;--accent-text:#fff;
--danger:#c81e1e;--ok:#15803d;--radius:6px;--radius-sm:4px;--shadow:0 1px 3px rgba(15,23,42,.18);color-scheme:light}
@media (prefers-color-scheme:dark){:root{--bg:#020617;--surface:#1e293b;--text:#f8fafc;--muted:#cbd5e1;--border:#64748b;--input:#0f172a;
--accent:#3b82f6;--danger:#ef4444;--ok:#22c55e;--shadow:0 1px 3px rgba(0,0,0,.6);color-scheme:dark}}
*{box-sizing:border-box}
html{font-size:15px}
body{margin:0;background:var(--bg);color:var(--text);font-family:system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",Arial,sans-serif;
line-height:1.45;-webkit-font-smoothing:antialiased}
a{color:var(--accent)}
.topbar{position:sticky;top:0;z-index:10;background:var(--surface);box-shadow:var(--shadow)}
.topbar-in{max-width:1100px;margin:0 auto;height:52px;padding:0 20px;display:flex;align-items:center;gap:12px}
.topbar h2{margin:0;font-size:1.35rem;font-weight:650;flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.topbar h2 span{color:var(--muted);font-weight:500}
#secnav{position:sticky;top:52px;z-index:9;max-width:1060px;margin:0 auto;display:flex;flex-wrap:wrap;gap:6px;padding:6px;
background:var(--surface);border:1px solid var(--border);border-top:0;border-radius:0 0 var(--radius) var(--radius);box-shadow:var(--shadow)}
#secnav:empty{display:none}
#secnav a{flex:none;color:var(--muted);font-weight:600;text-decoration:none;padding:7px 14px;border-radius:var(--radius-sm);white-space:nowrap}
#secnav a:hover{color:var(--text);background:var(--bg)}
#secnav a.active{background:var(--accent);color:var(--accent-text)}
.container{max-width:1100px;margin:0 auto;padding:20px 20px 40px}
.row,.column{margin:0;padding:0;width:auto}
.card{background:var(--surface);color:var(--text);border:1px solid var(--border);border-radius:var(--radius);box-shadow:var(--shadow);
margin:0 0 22px;padding:0;text-align:left;scroll-margin-top:110px}
.card-header{padding:10px 16px;border-bottom:1px solid var(--border);cursor:pointer;user-select:none;display:flex;align-items:center}
.card-header h3{margin:0;flex:1;font-size:.9rem;font-weight:700;text-transform:uppercase;letter-spacing:.06em;color:var(--muted)}
.card-header:after{content:"";width:8px;height:8px;border:solid var(--muted);border-width:0 2px 2px 0;transform:rotate(45deg);margin:-4px 4px 0;
transition:transform .2s}
.card.closed .card-header{border-bottom:0}
.card.closed .card-header:after{transform:rotate(-45deg);margin-top:0}
.card.closed .card-body{display:none}
.card-header:hover h3{color:var(--text)}
table{width:100%;border-collapse:collapse}
tr{display:grid;grid-template-columns:minmax(0,2fr) minmax(0,3fr);grid-template-areas:"key val" "lbl val";column-gap:20px;
align-items:center;padding:10px 16px;border-top:1px solid var(--border)}
tr:first-child{border-top:0}
td{padding:0;border:0;display:block}
.card-key{grid-area:key;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:.75rem;color:var(--muted);overflow-wrap:anywhere}
.card-val{grid-area:val}
.card-lbl{grid-area:lbl;font-size:.9rem;color:var(--muted);overflow-wrap:anywhere}
.card-lbl strong{color:var(--text);font-weight:600}
.card-lbl span[id$="_GRP"]{float:right;margin-left:8px}
.card-lbl span[id$="_GRP"] input{height:auto;min-width:0;width:auto;margin:0 4px 0 0;vertical-align:middle}
.card-val-ctrl{position:relative;display:flex;align-items:center;gap:8px}
input,select,textarea{width:100%;min-width:0;height:38px;padding:0 10px;font:inherit;color:var(--text);background:var(--input);
border:1px solid var(--border);border-radius:var(--radius-sm);transition:border-color .15s,box-shadow .15s}
textarea{height:auto;padding:8px 10px}
input:focus,select:focus,textarea:focus{outline:0;border-color:var(--accent);box-shadow:0 0 0 3px rgba(59,130,246,.35)}
input::placeholder{color:var(--muted);opacity:.8}
button{background:var(--accent);color:var(--accent-text);border:0;border-radius:var(--radius-sm);padding:9px 16px;font:inherit;font-weight:600;
cursor:pointer;margin:0;transition:filter .15s,transform .05s}
button:hover{filter:brightness(1.08)}
button:active{transform:scale(.97);filter:brightness(.92)}
button[name=_RBT],button[name=_RST]{background:var(--danger)}
.card:has(>button){display:flex;flex-wrap:wrap;gap:8px;padding:14px 16px}
/* Menu (burger) top right: Firmware-Update, Backup, Restore, Diagnostics, Reboot, Defaults */
.topbar-in{position:relative}
#menuBtn{width:40px;height:36px;padding:0;flex:none;background:transparent;border-radius:var(--radius-sm);display:flex;align-items:center;justify-content:center}
#menuBtn:hover,#menuBtn[aria-expanded=true]{background:var(--bg);filter:none}
#menuBtn span,#menuBtn span:before,#menuBtn span:after{display:block;width:20px;height:2px;border-radius:1px;background:var(--text);position:relative}
#menuBtn span:before,#menuBtn span:after{content:"";position:absolute;left:0}
#menuBtn span:before{top:-6px}#menuBtn span:after{top:6px}
#menu{position:absolute;right:20px;top:48px;z-index:20;min-width:220px;padding:6px;display:flex;flex-direction:column;gap:2px;
background:var(--surface);border:1px solid var(--border);border-radius:var(--radius);box-shadow:0 6px 20px rgba(15,23,42,.25)}
#menu[hidden]{display:none}
#menu button,#menu a{display:block;width:100%;text-align:left;background:transparent;color:var(--text);font-weight:500;padding:9px 12px;
border-radius:var(--radius-sm);text-decoration:none;font-size:1rem;transform:none}
#menu button:hover,#menu a:hover{background:var(--bg);filter:none}
#menu button[name=_RBT],#menu button[name=_RST]{color:var(--danger);background:transparent}
#menu button[name=_RBT]:hover,#menu button[name=_RST]:hover{background:var(--bg)}
#menu hr{border:0;border-top:1px solid var(--border);margin:4px 2px}
#msg{color:var(--muted)!important}
.accordBtt{width:34px;height:34px;flex:none;cursor:pointer;border-radius:var(--radius-sm);position:relative}
.accordBtt:hover{background:var(--bg)}
.accordBtt:before,.accordBtt:after{content:"";position:absolute;left:11px;width:10px;height:10px;border:solid var(--muted);border-width:0 2px 2px 0;
transform:rotate(45deg);transition:transform .2s}
.accordBtt:before{top:6px}.accordBtt:after{top:13px}
.accordBtt.open:before,.accordBtt.open:after{transform:rotate(-135deg)}
.accordBtt.open:before{top:11px}.accordBtt.open:after{top:18px}
/* Firmware update page */
.card-header.static{cursor:default}.card-header.static:after{display:none}
.ota-body{padding:16px}
.ota-hint{margin:0 0 14px;color:var(--muted)}
.ota-hint b{color:var(--text)}
input[type=file]{height:auto;padding:6px}
input[type=file]::file-selector-button{background:var(--accent);color:var(--accent-text);border:0;border-radius:var(--radius-sm);
padding:7px 14px;margin-right:12px;font:inherit;font-weight:600;cursor:pointer}
.ota-body progress{display:block;width:100%;height:10px;margin:14px 0 8px;accent-color:var(--accent)}
#upl_status{font-weight:600;min-height:1.4em}
#upl_status.err{color:var(--danger)}#upl_status.ok{color:var(--ok)}
#upl_status font{color:inherit!important}
.ota-body form{margin:0 0 6px}
#bytes_uploaded{margin:4px 0 14px;color:var(--muted);font-size:.9rem}
/* Simple pages: upload, messages */
body>div[style*="text-align:center"],body>div[style*="text-align: center"]{max-width:600px;margin:20px auto;padding:0 20px}
body>div[style] form{background:var(--surface);border:1px solid var(--border);border-radius:var(--radius);box-shadow:var(--shadow);padding:20px}
progress{width:100%!important;height:12px!important;accent-color:var(--accent)}
@media (max-width:1100px){#secnav{margin:0 20px}}
@media (max-width:700px){.topbar-in,.container{padding-left:10px;padding-right:10px}
#menu{right:10px;left:10px;min-width:0}
#secnav{margin:0 10px;flex-wrap:nowrap;overflow-x:auto}
tr{grid-template-columns:1fr;grid-template-areas:"key" "lbl" "val";row-gap:4px}
.card-val{margin-top:4px}}
</style>)=====";
// Html controls
PROGMEM const char CONFIGASSIST_HTML_CSS_CTRLS[] = R"=====(
<style>
/* toggle switch */
.switch{position:relative;display:inline-block;width:48px;height:28px;flex:none}
.switch input{opacity:0;width:0;height:0;min-width:0;position:absolute}
.slider{position:absolute;inset:0;border-radius:999px;cursor:pointer;background:var(--border);transition:background .2s}
.slider:before{content:"";position:absolute;left:3px;top:3px;width:22px;height:22px;border-radius:50%;background:#fff;
box-shadow:0 1px 3px rgba(0,0,0,.3);transition:transform .2s}
input:checked+.slider{background:var(--accent)}
input:checked+.slider:before{transform:translateX(20px)}
input:focus-visible+.slider{box-shadow:0 0 0 3px rgba(59,130,246,.35)}
/* range */
input[type=range]{-webkit-appearance:none;appearance:none;height:6px;padding:0;border:0;border-radius:999px;background:var(--border);flex:1;
accent-color:var(--accent)}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:20px;height:20px;border-radius:50%;background:var(--accent);cursor:pointer}
input[type=range]::-moz-range-thumb{width:20px;height:20px;border:0;border-radius:50%;background:var(--accent);cursor:pointer}
.range-min,.range-max{color:var(--muted);font-size:.85rem}
.range-value{position:absolute;top:-22px}
.range-value span{display:block;position:absolute;left:50%;transform:translateX(-50%);padding:0 6px;border-radius:var(--radius-sm);
background:var(--accent);color:var(--accent-text);font-size:.8rem;font-weight:600;white-space:nowrap}
.selectField{height:38px}
</style>)=====";

PROGMEM const char CONFIGASSIST_HTML_SCRIPT[] = R"=====(
<script>
const $ = document.querySelector.bind(document);
const $$ = document.querySelectorAll.bind(document);
document.addEventListener('DOMContentLoaded', function (event) {
  let abortScanControler = null;
  let scanTimer = null;
  let setTimeTimer = null;
  let refreshInterval = 20000;
  const toggleAcord = $("#toggleAcord");

  toggleAcord.addEventListener('click', function (event) {
    if(event.target.classList.contains("open")){
      event.target.classList.remove("open");
      event.target.classList.add("closed");
      $$('.card-header').forEach(el => {
        el.parentElement.classList.remove("closed");
        el.parentElement.classList.add("open");
      });
    }else{
      event.target.classList.remove("closed");
      event.target.classList.add("open");
      $$('.card-header').forEach(el => {
        el.parentElement.classList.remove("open");
        el.parentElement.classList.add("closed");
      });
    }
  });

  function updateRange(range) {
    const rangeVal = $('#'+range.id).parentElement.children.rangeVal;
    const rangeFontSize = parseInt(window.getComputedStyle($('input[type=range]')).fontSize);
    let position = (range.clientWidth - rangeFontSize) * (range.value - range.min) / (range.max - range.min);
    position += range.offsetLeft + (rangeFontSize / 2);
    rangeVal.innerHTML = '<span>'+range.value+'</span>';
    rangeVal.style.left = 'calc('+position+'px)';
  }

  function closeAllCards(target, toggle=false){
    $$('.card-header').forEach(el => {
      if(el != target)
        el.parentElement.classList.add("closed");
      else
        if(!toggle) el.parentElement.classList.remove("closed");
    });
  }

  // Accordion
  $$('.card-header').forEach(el => {
    if(el.parentElement.classList.contains("accordion")){
      if(el.parentElement.classList.contains("toggle")){
        el.addEventListener("click", function (event) {
          closeAllCards(event.target.parentElement, true)
        });
      }else{
        el.addEventListener("click", function (event) {
          closeAllCards(event.target.parentElement)
        });
      }
    }
  });

  //Update all ranges
  $$('input[type=range]').forEach(el => {updateRange(el);});

  // input events
  document.addEventListener("input", function (event) {
    if (event.target.type === 'range') updateRange(event.target);
  });

  // recalc range markers positions
  window.addEventListener('resize', function (event) {
    $$('input[type=range]').forEach(el => {updateRange(el);});
  });

  // Add button handlers
  $$('button[type=button]').forEach(el => {
    el.addEventListener('click', function (event) {
      if(event.returnValue) updateKey(event.target.name, 1);
    });
  });

  // Add password view handlers
  $$('input[type=password]').forEach(el => {
    el.addEventListener('keyup', function (event) {
      const passV = $('#_PASS_VIEW_' + event.target.name + "_GRP");
      if(passV)
        passV.style.display = "block";
    });
    el.addEventListener('focus', function (event) {
      this.select();
    });
  });

  // Add dblClick handlers
  $$('input').forEach(el => {
    el.addEventListener('dblclick', function (event) {
      updateKey(event.target.name, event.target.value);
    });
  });

   // onChange events
  document.addEventListener("change", function (event) {
    const e = event.target;
    var value = e.value.trim();
    const et = event.target.type;

    if( e.name.includes("_PASS_VIEW") ){
      var no = getKeyNo(e.name);
      const p = e.parentElement.parentElement.parentElement.children[1].children[0]
      if(e.checked) p.type = "text";
      else p.type = "password";
      return;
    }

    if( e.name.includes("{CA_ST_PASSWD_KEY}") ){
      const no = getKeyNo(e.name);
      const passV = $('#_PASS_VIEW' + no + "_GRP");
      if(passV)
        passV.style.display = "block";
    }

    if (e.nodeName == 'INPUT' || e.nodeName == 'SELECT') {
      if (e.type === 'checkbox') updateKey(e.id, e.checked ? 1 : 0);
      else updateKey(e.id, value);
    }else if(e.nodeName == 'TEXTAREA'){
      const fileKey = e.name + "_F";
      value += "&"+fileKey+"=" + $('#'+fileKey).value;
      updateKey(e.id, value);
    }
  });

  function sleep(delay) {
    var start = new Date().getTime();
    while (new Date().getTime() < start + delay);
  }

  // Save config before unload
  window.addEventListener('beforeunload', function (event) {
    updateKey("_SAVE", 1);
    console.log("Unload.. Saved ini");
    sleep(500);
  });

  function getKeyNo(key){
    n = key[key.length - 1];
    no = "";
    if(parseInt(n)) no += n;
    return no;
  }

  async function updateKey(key, value) {
    if(value == null ) return;
    const baseHost = document.location.origin;
    // encodeURIComponent: '&', '#', '+' and '%' in values (e.g. passwords) must reach the device unchanged
    var url = baseHost + "/cfg?" + encodeURIComponent(key) + "=" + encodeURIComponent(value)

    if (key=="_RBT"){
      let nowUTC = Math.floor(new Date().getTime() / 1000);
      document.location = url+"&_TS="+ nowUTC;
    }else if ( key=="_DWN" || key=="_UPG" || key=="_FWC" || key.includes('_PASS_VIEW') ){
      return;
    }
    //console.log("Request ", url);    
    if (typeof abortScan === 'function')  abortScan();
    
    const response = await fetch(url);
    if (!response.ok){
      const html = await response.text();
      if(html!="") $('#msg').innerHTML = html;
      // Rejected values (e.g. a too short password) were not saved
      if(html.startsWith("ERROR:")){
        alert(html);
        const el = document.getElementsByName(key)[0];
        if(el && el.type == "password") el.value = "";
      }
    }else if(key=="_RST"){
      const html = await response.text();
      if(html.startsWith("OK:"))
        document.location = baseHost + "/cfg"
      else
        console.log(html)
    }
  }
  /*{SUB_SCRIPT_ONLOADED}*/
})
)=====";

#if (CA_USE_TIMESYNC)
PROGMEM const char CONFIGASSIST_HTML_SCRIPT_TIME_SYNC[] = R"=====(
  async function sendTime() {
    let now = new Date();
    let nowUTC = Math.floor(now.getTime() / 1000);
    let offs = now.getTimezoneOffset()/60;
    const baseHost = document.location.origin;
    const url = baseHost + "/cfg?clockUTC" + "=" + nowUTC + "&clockOffs=" + offs
    const response = await fetch(encodeURI(url));
    if (!response.ok){
      const html = await response.text();
      if(html!="" && $('#msg')) $('#msg').innerHTML = html;
    }
  }

  setTimeTimer = setTimeout(sendTime, 500);)=====";
#endif

#if (CA_USE_TESTWIFI)
// Test wifi
PROGMEM const char HTML_TEST_ST_CONNECTION_LINK[] =
R"=====(<a href="#" title="Test ST connection" onClick="testWifi('{wifi_no}'); return false;" id="_TEST_WIFI{wifi_no}">Test connection</a>)=====";

PROGMEM const char CONFIGASSIST_HTML_SCRIPT_TEST_ST_CONNECTION[] = R"=====(
async function testWifi(no="") {
  const baseHost = document.location.origin;
  const url = encodeURI( baseHost + "/cfg?_TEST_WIFI="+no )
  document.body.style.cursor  = 'wait';
  const ed = "st_ssid" + no;
  const lbl = ed + "-lbl"
  const res = ed + "_res"
  const res_link = ed + "_res_link"
  if($("#_TEST_WIFI"+no).innerHTML == "Testing..") return;
  $("#_TEST_WIFI"+no).innerHTML = "Testing.."
  if($("#"+res)) $("#"+res).innerHTML = ""
  if($("#"+res_link)) $("#"+res_link).style.display = "none";
  try {
    const response = await fetch(url);
    if (response.ok){
      var j = await response.json();
      if(!$("#"+res)){
        $("#"+lbl).innerHTML += "<br><span id=\"" + res + "\"></span>&nbsp;"
        $("#"+lbl).innerHTML += "<a target=\"_blank\" style=\"display: none\" id=\"" + res_link + "\" href=\"\">" + "</a>"
      }

      if(j.status=="Success"){
        $("#"+res).innerHTML = "<font color='Green'><b>" + j.status + "</b></font>";
        $("#"+res).innerHTML +="&nbsp;Rssi: " + j.rssi
        $("#"+res).innerHTML += "&nbsp;IP: "
        $("#"+res_link).innerHTML = j.ip
        $("#"+res_link).href = "http://" + j.ip;
        $("#"+res_link).style.display = "";
      }else{
        $("#"+res).innerHTML = "<font color='red'><b>" + j.status + "</b></font>";
        $("#"+res).innerHTML += "&nbsp;Code: " + j.code;
        $("#"+res_link).style.display = "none;";
      }
    }else{
      alert("Fail: " + response.text());
    }
  } catch(e) {
    alert(e + "\n" + url)
  }
  $("#_TEST_WIFI"+no).innerHTML = "Test connection"
  document.body.style.cursor  = 'default';
  //if($('#msg')) $('#msg').innerHTML = JSON.stringify(j);
}
)=====";
#endif

#if (CA_USE_WIFISCAN)
PROGMEM const char CONFIGASSIST_HTML_SCRIPT_WIFI_SCAN[] = R"=====(
  function abortScan(){  
    if(abortScanControler == null) return;
    abortScanControler.abort(); 
    clearTimeout(scanTimer);
    scanTimer = setTimeout(getWifiScan, refreshInterval);
  }
  async function getWifiScan() {
    const baseHost = document.location.origin;
    const url = baseHost + "/scan"
    abortScanControler = new AbortController();   
    const signal = abortScanControler.signal;
    options = {}
    options.signal = signal;

    // Cancel the request after 15 seconds
    //setTimeout(() => { abortScan(); }, 15000);

    try{
      const response = await fetch(encodeURI(url), options);
      var json = await response.json();
      if (!response.ok){
        console.log('Error:', json)
      }else{
        if(json.length == 1 && Object.keys(json[0]).length < 2 ) throw new Error('Empty json');;
        json = json.sort((a, b) => {
          if (a.rssi > b.rssi) {
            return -1;
          }
        });
        var options = "";
        for(n in json){
          options  += '<option value="' + json[n].ssid + '"></option>\n'
        }

        eds = document.querySelectorAll("input[id*='st_ssid']")
        for (i = 0; i < eds.length; ++i) {
          ed = eds[i]
          id = ed.id.replace("st_ssid","")
          const td = ed.parentElement

          if(!ed.getAttribute('list')){
            list = document.createElement('datalist')
            list.id = 'st_wifi_list'+id
            td.appendChild(list)
            $('#st_wifi_list'+id).innerHTML =  options
            ed.setAttribute('list','st_wifi_list'+id)
          }else{
            $('#st_wifi_list'+id).innerHTML =  options
          }
        }
      }
    } catch(e) {
      console.log(e)
    }
    clearTimeout(scanTimer);
    scanTimer = setTimeout(getWifiScan, refreshInterval);
  }

  scanTimer = setTimeout(getWifiScan, 3000);)=====";
#endif

// Template for password view check group
PROGMEM const char CONFIGASSIST_HTML_CHECK_VIEW_PASS[] =
R"=====(<span id="{key}_GRP" style="display: none;">
            <input type="checkbox" style="height:auto; min-width:auto; width:auto;" id="{key}" name="{key}" {chk}/>
            <label for="{key}">{label}</label></span>)=====";

// Template for one input text box
PROGMEM const char CONFIGASSIST_HTML_TEXT_BOX[] =
R"=====(<input id="{key}" name="{key}" length="64" value="{val}">)=====";

// Template for one input text area
PROGMEM const char CONFIGASSIST_HTML_TEXT_AREA[] =
R"=====(<textarea id="{key}" name="{key}" rows="auto" cols="auto">{val})=====";

// Template for one input text area file name
PROGMEM const char CONFIGASSIST_HTML_TEXT_AREA_FNAME[] =
R"=====(<input type="hidden" id="{key}" name="{key}" value="{val}">)=====";

// Template for one input check box
PROGMEM const char CONFIGASSIST_HTML_CHECK_BOX[] = R"=====(
            <div class="card-val-ctrl">
              <div class="switch">
                  <input id="{key}" name="{key}" type="checkbox"{chk}>
                  <label class="slider" for="{key}"></label>
              </div>
            </div>)=====";

// Template for one input select box
PROGMEM const char CONFIGASSIST_HTML_SELECT_BOX[] = R"=====(
            <select id="{key}" name="{key}" style="width:100%">
{opt}
            </select>)=====";

// Template for one input select option
PROGMEM const char CONFIGASSIST_HTML_SELECT_OPTION[] =
R"=====(               <option value="{optVal}"{sel}>{optName}</option>)=====";

// Template for one input select datalist option
PROGMEM const char CONFIGASSIST_HTML_SELECT_DATALIST_OPTION[] =
R"=====(               <option value="{optVal}"></option>)=====";

// Template for one input select datalist
PROGMEM const char CONFIGASSIST_HTML_DATA_LIST[] =
R"=====(<input type="text" id="{key}" name="{key}" list="{key}_list" value="{val}"/>
          <datalist id="{key}_list">
{opt}
          </datalist>)=====";

// Template for one input select range <label for="{key}">{key}</label>
PROGMEM const char CONFIGASSIST_HTML_INPUT_RANGE[] = R"=====(
            <div class="card-val-ctrl">
              <div class="range-min">{min}</div>
              <input title="{lbl}" type="range" id="{key}" name="{key}" min="{min}" max="{max}" value="{val}">
              <div class="range-value" name="rangeVal"></div>
              <div class="range-max">{max}</div>
            </div>)=====";

// Template html body
PROGMEM const char CONFIGASSIST_HTML_BODY[] = R"=====(
</head>
<body>
<div class="topbar"><div class="topbar-in">
  <h2>{host_name}</h2>
  <div title="Collapse / Expand all" id="toggleAcord" class="accordBtt closed"></div>
  <button id="menuBtn" title="Menu" aria-label="Menu" aria-expanded="false" aria-controls="menu"><span></span></button>
  <div id="menu" hidden></div>
</div></div>
<nav id="secnav"></nav>
<div class="container">
  <div class="row">
    <div class="column">)====="; 

// Template for one line start
PROGMEM const char CONFIGASSIST_HTML_LINE_S[] = R"=====(
          <tr>
            <td class="card-key">{key}</td>
            <td class="card-val">{elm})=====";
// Template for one line end
PROGMEM const char CONFIGASSIST_HTML_LINE_E[] = R"=====(
            </td>
            <td class="card-lbl">{lbl}</td>
          </tr>)=====";
/*/ Template for one line
PROGMEM const char CONFIGASSIST_HTML_LINE[] = R"=====(
          <tr>
            <td class="card-key">{key}</td>
            <td class="card-val">{elm}</td>
            <td class="card-lbl">{lbl}</td>
          </tr>)=====";
*/
// Seperator line
PROGMEM const char CONFIGASSIST_HTML_SEP[] = R"=====(
      <div class="card">
        <div class="card-header" onClick="this.parentElement.classList.toggle('closed')">
          <h3>{val}</h3>
        </div>
        <div class="card-body">
        <table>)=====";

// Close the seperator
PROGMEM const char CONFIGASSIST_HTML_SEP_CLOSE[] = R"=====(
        </table>
        </div> <!-- card-body -->
      </div><!-- card -->)=====";

// Template for page end
PROGMEM const char CONFIGASSIST_HTML_END[] = R"=====(
      </table>
     </div> <!-- card-body -->
     </div> <!-- card -->
     <div class="card">
        <button type="button" title="Go to home" onClick="window.location.href = '/'" name="_SAVE">Home</button>
        <button type="button" title="Save the configuration and restart the device" onClick="if(!confirm('Save the configuration and restart the device?')) return false;" name="_RBT">Save &amp; Restart</button>
        <button type="button" title="Backup configuration" onClick="window.location.href = '/cfg?_DWN=1'" name="_DWN">Backup</button>
        <button type="button" title="Restore configuration" onClick="window.location.href = '/upl'" name="_UPL">Restore</button>
        <button type="button" title="Reset values to defaults" onClick="if(!confirm('Reset to default values?')) return false;" name="_RST">Defaults</button>
        <!--extraButtons-->
     </div> <!-- card -->
    </div> <!-- column -->
  <center><small id="msg">ConfigAssist Ver: {appVer}</small></center>
  </div> <!-- row -->
</div> <!-- container -->
<script>
// Menu: the action buttons move from the bottom of the page into the menu top right. Their click handlers are
// attached by the ConfigAssist script (button[type=button]), so they keep working.
(function(){
  const menu = document.getElementById("menu"), btn = document.getElementById("menuBtn");
  const bar = document.querySelector("button[name=_RBT]") && document.querySelector("button[name=_RBT]").parentElement;
  if (!bar) { btn.remove(); return; }
  const take = n => bar.querySelector("button[name=" + n + "]");
  const add = el => { if (el) menu.appendChild(el); };
  add(take("_UPG")); add(take("_DWN")); add(take("_UPL")); add(take("_FWC"));
  const diag = document.createElement("a"); diag.href = "/diag"; diag.textContent = "Diagnostics"; diag.title = "Status and diagnostics (/diag)";
  menu.appendChild(diag);
  menu.appendChild(document.createElement("hr"));
  add(take("_RBT")); add(take("_RST"));
  bar.remove();   // the remaining "Home" button only reloads this page
  const show = open => { menu.hidden = !open; btn.setAttribute("aria-expanded", open); };
  btn.addEventListener("click", e => { e.stopPropagation(); show(menu.hidden); });
  document.addEventListener("click", e => { if (!menu.hidden && !menu.contains(e.target)) show(false); });
  menu.addEventListener("click", e => { if (e.target.closest("button,a")) setTimeout(() => show(false), 0); });
  document.addEventListener("keydown", e => { if (e.key == "Escape") show(false); });
})();
// Section navigation below the title bar (like the tabs of the panel webinterface)
(function(){
  const nav = document.getElementById("secnav");
  const links = [];
  document.querySelectorAll(".card-header h3").forEach((h, i) => {
    const card = h.closest(".card");
    card.id = "sec" + i;
    const a = document.createElement("a");
    a.href = "#sec" + i; a.textContent = h.textContent;
    a.addEventListener("click", () => card.classList.remove("closed"));
    nav.appendChild(a); links.push([a, card]);
  });
  const mark = () => {
    let cur = links.length ? links[0][0] : null;
    links.forEach(([a, c]) => { if (c.getBoundingClientRect().top < 130) cur = a; });
    // At the end of the page the last sections can not scroll to the top
    if (links.length && window.innerHeight + window.scrollY >= document.documentElement.scrollHeight - 2) cur = links[links.length - 1][0];
    links.forEach(([a]) => a.classList.toggle("active", a === cur));
  };
  window.addEventListener("scroll", mark, {passive: true}); mark();
})();
</script>
</body>
</html>
)=====";

// OTA Upload button
PROGMEM const char HTML_UPGRADE_BUTTON[] =
R"=====(<button type="button" title="Upload a new firmware" onClick="window.location.href = '/ota'" name="_UPG">Firmware-Update</button>)=====";

// Firmware check from url button
PROGMEM const char HTML_FIRMWCHECK_BUTTON[] =
R"=====(<button type="button" title="Online firmware check" onClick="window.location.href = '/fwc'" name="_FWC">Firmware</button>)=====";
