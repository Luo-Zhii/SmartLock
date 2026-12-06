// TỰ ĐỘNG SINH TỪ web/ — KHÔNG SỬA TAY. Chạy: python3 web/generate_headers.py
const char PAGE_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>Smart Lock</title>
<style>
:root{--bg:#0b1120;--bg2:#0f172a;--card:#141c2e;--card2:#182238;--line:#24304c;--line2:#33415c;--txt:#e7edf6;--muted:#8b99ae;--faint:#5f6f88;--accent:#4c8dff;--ok:#34d399;--bad:#f87171;--warn:#f0b429}
[data-theme="light"]{--bg:#eef2f7;--bg2:#e3eaf3;--card:#ffffff;--card2:#f7f9fc;--line:#dce4ef;--line2:#c6d1e0;--txt:#17243a;--muted:#5b6a80;--faint:#8292a7;--accent:#2f6bff;--ok:#0e9f6e;--bad:#dc2626;--warn:#b45309}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;padding:0}
html{background:var(--bg)}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Helvetica Neue",Arial,sans-serif;background:radial-gradient(880px 600px at 50% -12%,var(--bg2) 0%,var(--bg) 58%) fixed;color:var(--txt);min-height:100dvh;padding:calc(14px + env(safe-area-inset-top)) 16px calc(22px + env(safe-area-inset-bottom));-webkit-font-smoothing:antialiased;font-size:15px;line-height:1.45}
.wrap{max-width:400px;margin:0 auto}
header{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:16px}
.brand{display:flex;align-items:center;gap:10px;min-width:0}
.mark{width:40px;height:40px;border-radius:12px;background:linear-gradient(135deg,#3b82f6,#1e3a8a);display:flex;align-items:center;justify-content:center;color:#fff;flex:none;box-shadow:0 4px 14px -6px rgba(59,130,246,.5)}
.mark svg{width:21px;height:21px}
.brand h1{font-size:16px;font-weight:600;margin:0;letter-spacing:.1px}
.brand p{font-size:12px;color:var(--muted);margin:2px 0 0}
.head-act{display:flex;align-items:center;gap:8px;flex:none}
.live{display:flex;align-items:center;gap:7px;font-size:12px;color:var(--muted);background:var(--card);border:1px solid var(--line);border-radius:999px;padding:7px 12px}
.live i{width:7px;height:7px;border-radius:50%;background:var(--ok)}
.live.off i{background:var(--bad)}
.icon-btn{width:40px;height:40px;border:1px solid var(--line);border-radius:12px;background:var(--card);color:var(--muted);display:flex;align-items:center;justify-content:center;cursor:pointer;flex:none;transition:color .15s,border-color .15s}
.icon-btn:hover{color:var(--txt);border-color:var(--line2)}
.icon-btn svg{width:19px;height:19px}
.card{background:linear-gradient(180deg,var(--card),var(--card2));border:1px solid var(--line);border-radius:16px;padding:18px 18px 16px}
.status{text-align:center}
.label{font-size:11px;font-weight:600;letter-spacing:1.7px;color:var(--faint);text-transform:uppercase}
#big{font-size:40px;font-weight:700;letter-spacing:.5px;margin:14px 0 3px;font-variant-numeric:tabular-nums}
#smsg{min-height:21px;font-size:14px;color:var(--muted);margin:0 0 13px}
.c-bad{color:var(--bad)}.c-ok{color:var(--ok)}.c-warn{color:var(--warn)}
.blink{animation:bl .5s steps(1) infinite}
@keyframes bl{50%{opacity:.3}}
.chips{display:flex;gap:8px;justify-content:center}
.chip{flex:1;min-width:0;background:var(--card);border:1px solid var(--line);border-radius:10px;padding:9px 6px;font-size:12px;color:var(--muted);display:flex;align-items:center;justify-content:center;gap:6px}
.chip .dot{width:7px;height:7px;border-radius:50%;flex:none}
.dot.ok{background:var(--ok)}.dot.bad{background:var(--bad)}.dot.warn{background:var(--warn)}.dot.off{background:var(--faint)}
#sAi{display:none;margin-top:8px}
#sAi.ok{color:var(--ok)}#sAi.bad{color:var(--bad)}
#warn{display:none;margin-top:12px;padding:11px 13px;border-radius:12px;font-size:13px;color:var(--warn);background:color-mix(in srgb,var(--warn) 9%,transparent);border:1px solid color-mix(in srgb,var(--warn) 32%,transparent)}
.panel{margin-top:14px}
#dots{font-size:26px;letter-spacing:6px;text-align:center;height:38px;line-height:38px;color:var(--muted)}
#dots span.on{color:var(--accent)}
#tries{text-align:center;font-size:12px;color:var(--warn);min-height:16px;margin-bottom:6px}
.pad{display:grid;grid-template-columns:repeat(3,1fr);gap:11px}
.pad button{height:60px;font-size:22px;font-weight:500;border:1px solid var(--line2);border-radius:14px;background:linear-gradient(180deg,var(--card2),var(--card));color:var(--txt);cursor:pointer;touch-action:manipulation;transition:transform .06s,background .15s}
.pad button:active{transform:scale(.95);background:var(--line)}
.pad .ok{border-color:color-mix(in srgb,var(--ok) 35%,transparent);background:color-mix(in srgb,var(--ok) 13%,transparent);color:var(--ok)}
.pad .clr{border-color:color-mix(in srgb,var(--bad) 32%,transparent);background:color-mix(in srgb,var(--bad) 11%,transparent);color:var(--bad)}
#msg{min-height:22px;margin:13px 0 2px;text-align:center;font-size:14px}
.ok-msg{color:var(--ok)}.err-msg{color:var(--bad)}
.btn{width:100%;min-height:46px;padding:12px;border:1px solid color-mix(in srgb,var(--accent) 42%,transparent);border-radius:12px;background:color-mix(in srgb,var(--accent) 13%,transparent);color:var(--accent);font-size:15px;font-weight:600;cursor:pointer;margin-top:10px;touch-action:manipulation}
.btn:active{opacity:.8}
details{background:var(--card);border:1px solid var(--line);border-radius:14px;margin-top:12px;overflow:hidden}
summary{min-height:46px;padding:14px 16px;font-size:14px;font-weight:500;cursor:pointer;list-style:none;display:flex;align-items:center;justify-content:space-between}
summary::-webkit-details-marker{display:none}
summary::after{content:"+";color:var(--muted);font-size:16px;font-weight:400}
details[open] summary::after{content:"–"}
.dbody{padding:0 16px 16px}
input{padding:12px;margin:5px 0;border-radius:11px;border:1px solid var(--line2);width:100%;font-size:16px;background:var(--bg);color:var(--txt);outline:none}
input:focus{border-color:var(--accent)}
.hint{font-size:12px;color:var(--muted);margin:4px 0 0}
#log{list-style:none;padding:0;margin:4px 0 0;font-size:13px;color:var(--muted)}
#log li{padding:8px 0;border-bottom:1px solid var(--line);overflow-wrap:anywhere}
#log li:last-child{border-bottom:none}
.cam{margin-top:12px;padding:14px}
.camhead{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-bottom:10px}
.view{position:relative;aspect-ratio:4/3;border-radius:12px;overflow:hidden;background:var(--bg);border:1px solid var(--line)}
.view img{display:block;width:100%;height:100%;object-fit:cover}
#camOff{position:absolute;inset:0;display:none;align-items:center;justify-content:center;padding:12px;text-align:center;font-size:14px;color:var(--muted)}
.view.off #camOff{display:flex}.view.off img{visibility:hidden}
.tbtn{min-height:44px;padding:0 14px;border:1px solid var(--line2);border-radius:10px;background:var(--card);color:var(--muted);font-size:13px;cursor:pointer;flex:none;touch-action:manipulation}
.tbtn.on{color:var(--warn);border-color:color-mix(in srgb,var(--warn) 40%,transparent)}
.tbtn svg{width:15px;height:15px;vertical-align:-2px;margin-right:5px}
.camfoot{display:flex;justify-content:flex-end;margin-top:10px}
.scanrow{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}
.scanrow a.tbtn{display:inline-flex;align-items:center;text-decoration:none;line-height:1;min-height:44px;padding:0 14px}
#scanTxt{display:none;margin-top:8px}
body.screen-only .scanrow{display:none}
#evl{display:none;margin-top:14px}
.evs{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px;margin-top:8px}
.evs a{display:block;min-width:0;color:var(--muted);text-decoration:none;font-size:11px}
.evs img{display:block;width:100%;aspect-ratio:4/3;object-fit:cover;border-radius:8px;background:var(--bg);border:1px solid var(--line)}
.evs span{display:block;margin-top:4px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.evs .hot span{color:var(--bad)}
body.screen-only .cam{padding:14px}
body.screen-only .view{width:min(100%,64vh);margin:0 auto}
body.screen-only .camfoot,body.screen-only #evl{display:none!important}
body.screen-only{padding:0;display:flex;align-items:center;justify-content:center;min-height:100dvh}
body.screen-only header{display:none}
body.screen-only .wrap{width:100%;max-width:92vw}
body.screen-only .ctrl,body.screen-only #warn{display:none!important}
body.screen-only .status{padding:26px 20px}
body.screen-only #big{font-size:min(16vw,96px)}
body.screen-only #smsg{font-size:min(4.5vw,28px);min-height:6vw}
body.screen-only .chip{font-size:3.6vw}
</style>
</head>
<body>
<div class="wrap">
<header>
<div class="brand"><div class="mark"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/></svg></div><div><h1>Smart Lock</h1><p>ESP32 · điều khiển cửa</p></div></div>
<div class="head-act">
<div class="live" id="live"><i></i><span id="liveTxt">Trực tuyến</span></div>
<button class="icon-btn" id="themeBtn" aria-label="Đổi sáng tối"><svg id="iconSun" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M6.34 17.66l-1.41 1.41M19.07 4.93l-1.41 1.41"/></svg><svg id="iconMoon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/></svg></button>
</div>
</header>
<div class="card status">
<div class="label">Trạng thái cửa</div>
<div id="big">...</div>
<div id="smsg"></div>
<div class="chips"><div class="chip" id="sMotion"><span class="dot off"></span><span></span></div><div class="chip" id="sAlarm"><span class="dot off"></span><span></span></div></div>
<div class="chip" id="sAi">--</div>
<div class="scanrow"><button class="tbtn" id="scanBtn" onclick="scanNow()"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M4 7V5a2 2 0 0 1 2-2h2M16 3h2a2 2 0 0 1 2 2v2M20 17v2a2 2 0 0 1-2 2h-2M8 21H6a2 2 0 0 1-2-2v-2"/></svg>Quét mặt</button><a class="tbtn" id="enrollLink" target="_blank" rel="noopener"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 5v14M5 12h14"/></svg>Thêm khuôn mặt</a></div>
<div class="chip" id="scanTxt"></div>
</div>
<div class="card cam">
<div class="camhead"><div class="label">Camera trước cửa</div><div class="live off" id="camLive"><i></i><span id="camTxt">Đang chờ</span></div></div>
<div class="view off" id="view"><img id="camImg" alt="Camera trước cửa"><div id="camOff">Chưa thấy ESP32-CAM (192.168.4.50)</div></div>
<div class="camfoot"><button class="tbtn" id="flashBtn" onclick="flash()"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2"/></svg>Đèn</button></div>
<div id="evl"><div class="label">Ảnh sự kiện</div><div class="evs" id="evs"></div></div>
</div>
<div id="warn">Khóa đang dùng PIN mặc định. Hãy đổi PIN ở mục "Đổi mã PIN" bên dưới.</div>
<div class="ctrl">
<div class="panel">
<div id="dots">----</div>
<div id="tries"></div>
<div class="pad">
<button onclick="press(1)">1</button><button onclick="press(2)">2</button><button onclick="press(3)">3</button>
<button onclick="press(4)">4</button><button onclick="press(5)">5</button><button onclick="press(6)">6</button>
<button onclick="press(7)">7</button><button onclick="press(8)">8</button><button onclick="press(9)">9</button>
<button class="clr" onclick="clr()">C</button><button onclick="press(0)">0</button><button class="ok" onclick="send()">OK</button>
</div>
<div id="msg"></div>
<button class="btn" onclick="lockNow()">Khóa ngay</button>
</div>
<details>
<summary>Đổi mã PIN</summary>
<div class="dbody">
<input id="oldPin" type="password" inputmode="numeric" autocomplete="off" placeholder="PIN cũ">
<input id="newPin" type="password" inputmode="numeric" autocomplete="off" placeholder="PIN mới (4-8 số)">
<p class="hint">Không dùng PIN dễ đoán như 0000, 1111, 1234, 4321.</p>
<button class="btn" onclick="changePin()">Lưu</button>
</div>
</details>
<details open>
<summary>Nhật ký</summary>
<div class="dbody"><ul id="log"></ul></div>
</details>
</div>
</div>
<script>
if(location.pathname === '/screen') document.body.classList.add('screen-only');
let pin = '';
function $(id){ return document.getElementById(id); }
function show(){
  const d = $('dots'); d.textContent = '';
  if(!pin.length){ d.textContent = '----'; return; }
  for(let i=0;i<pin.length;i++){ const s=document.createElement('span'); s.className='on'; s.textContent='●'; d.appendChild(s); }
}
function press(k){ if(pin.length < 8){ pin += k; show(); } }
function clr(){ pin = ''; show(); }
function msg(t, ok){ $('msg').textContent = t; $('msg').className = ok ? 'ok-msg' : 'err-msg'; }
function online(on){ $('live').className = on ? 'live' : 'live off'; $('liveTxt').textContent = on ? 'Trực tuyến' : 'Mất kết nối'; }
function mmss(s){ return s >= 60 ? Math.floor(s/60) + ':' + String(s%60).padStart(2,'0') : s + 's'; }

async function post(url, data){
  try{
    const r = await fetch(url, {method:'POST',
      headers:{'Content-Type':'application/x-www-form-urlencoded'},
      body:new URLSearchParams(data)});
    return await r.json();
  }catch(e){ return {ok:false, msg:'Mất kết nối với khóa'}; }
}
async function send(){
  if(pin.length < 4){ msg('PIN phải có 4-8 chữ số', false); return; }
  const j = await post('/unlock', {pin});
  msg(j.msg, j.ok); clr(); refresh();
}
async function scanNow(){ const j = await post('/face/scan', {}); msg(j.msg, j.ok); refresh(); }
async function lockNow(){ const j = await post('/lock', {}); msg(j.msg, j.ok); refresh(); }
async function changePin(){
  const o = $('oldPin'), n = $('newPin');
  if(!/^[0-9]{4,8}$/.test(n.value.trim())){ msg('PIN mới phải gồm 4-8 chữ số', false); return; }
  const j = await post('/changepin', {old:o.value, new:n.value});
  msg(j.msg, j.ok); o.value = ''; n.value = ''; refresh();
}
let cam = null, camLoop = false, flashOn = false, evKey = '';
const EV = {'pir':'Có người','bao-dong':'Báo động','nguoi-la':'Người lạ','sai-pin':'Sai PIN','mo-pin':'Mở bằng PIN'};
function camUrl(path, q){ return cam.src + path + '?key=' + encodeURIComponent(cam.key) + (q || ''); }
function camNext(){
  if(!cam || document.hidden){ setTimeout(camNext, 1000); return; }
  $('camImg').src = camUrl('/capture', '&t=' + Date.now());
}
$('camImg').onload = () => { $('view').classList.remove('off'); setTimeout(camNext, 300); };
$('camImg').onerror = () => { $('view').classList.add('off'); setTimeout(camNext, 3000); };
async function flash(){
  if(!cam) return;
  flashOn = !flashOn;
  $('flashBtn').classList.toggle('on', flashOn);
  try{ await fetch(camUrl('/flash', '&on=' + (flashOn ? 1 : 0)), {mode:'no-cors'}); }catch(e){}
}
function evName(t){ return t.startsWith('mat-') ? t.slice(4) : (EV[t] || t); }
function ago(s){ return s < 60 ? s + 's' : s < 3600 ? Math.floor(s/60) + ' phút' : Math.floor(s/3600) + ' giờ'; }
function renderCam(c){
  cam = c;
  $('camLive').className = c.online ? 'live' : 'live off';
  $('camTxt').textContent = c.online ? 'Trực tuyến' : 'Mất kết nối';
  if(!camLoop){ camLoop = true; camNext(); }
  const box = $('evs'), k = c.ev.map(e => e.i).join(',');
  $('evl').style.display = c.ev.length ? 'block' : 'none';
  if(k !== evKey){
    evKey = k; box.textContent = '';
    c.ev.forEach(e => {
      const a = document.createElement('a'), im = document.createElement('img'), sp = document.createElement('span');
      a.href = camUrl('/event', '&i=' + e.i); a.target = '_blank'; a.rel = 'noopener';
      if(e.t === 'nguoi-la' || e.t === 'bao-dong' || e.t === 'sai-pin') a.className = 'hot';
      im.alt = evName(e.t); im.dataset.n = 0;
      im.onerror = () => { const n = +im.dataset.n + 1; im.dataset.n = n; if(n < 5) setTimeout(() => { im.src = a.href + '&r=' + n; }, 1500); };
      im.src = a.href;
      a.append(im, sp); box.appendChild(a);
    });
  }
  [...box.children].forEach((a, n) => { a.lastChild.textContent = evName(c.ev[n].t) + ' · ' + ago(c.ev[n].ago); });
}
function big(text, cls){ $('big').textContent = text; $('big').className = cls; }
async function refresh(){
  try{
    const j = await (await fetch('/status', {cache:'no-store'})).json();
    online(true);
    if(j.alarm) big('ALARM', 'c-bad blink');
    else if(j.lockout > 0) big('WAIT ' + mmss(j.lockout), 'c-warn');
    else if(j.locked) big('LOCKED', 'c-bad');
    else big('OPEN', 'c-ok');
    $('smsg').textContent = j.msg || (j.motion && j.locked ? 'Mời nhập mã PIN...' : '');
    const m = $('sMotion'), mo = m.querySelector('span:last-child');
    if(!j.hasPir){ m.querySelector('.dot').className = 'dot off'; mo.textContent = 'Cảm biến tắt'; }
    else if(!j.locked){ m.querySelector('.dot').className = 'dot ok'; mo.textContent = 'Đã mở'; }
    else { m.querySelector('.dot').className = j.motion ? 'dot warn' : 'dot off'; mo.textContent = j.motion ? 'Có người' : 'Không có ai'; }
    const a = $('sAlarm'), ao = a.querySelector('span:last-child');
    a.querySelector('.dot').className = j.alarm ? 'dot bad' : 'dot off';
    ao.textContent = j.alarm ? 'Báo động' : 'Bình thường';
    $('tries').textContent = j.fails > 0 && j.lockout == 0 ? 'Còn ' + (j.maxFails - j.fails) + ' lần thử' : '';
    $('warn').style.display = j.weakPin ? 'block' : 'none';
    const ai = j.ai, sAi = $('sAi');
    if(ai && ai.on){
      sAi.style.display = 'flex';
      let t = ai.online ? 'Camera AI trực tuyến' : 'Camera AI mất kết nối';
      if(ai.last) t += ' · ' + ai.last + ' (' + ai.ago + 's)';
      if(ai.need2fa) t = 'Đã nhận diện ' + ai.last + ' · nhập PIN (' + ai.need2fa + 's)';
      sAi.textContent = t;
      sAi.className = 'chip ' + (ai.online ? 'ok' : 'bad');
      const M = {waiting:'Đang quét mặt...', ok:'Xin chào ' + (ai.scanName || ''), fail:'Không đúng khuôn mặt', noface:'Không thấy khuôn mặt, đứng gần hơn', timeout:'Máy chủ AI chưa trả lời'};
      const tx = $('scanTxt');
      if(M[ai.scan]){ tx.style.display = 'flex'; tx.textContent = M[ai.scan]; tx.className = 'chip ' + (ai.scan === 'ok' ? 'ok' : ai.scan === 'waiting' ? '' : 'bad'); }
      else tx.style.display = 'none';
      const el = $('enrollLink');
      if(ai.aiUrl && ai.online){ el.href = ai.aiUrl + '/enroll'; el.onclick = null; }
      else { el.href = '#'; el.onclick = () => { alert('Máy chủ AI chưa kết nối.\nNối laptop vào WiFi SmartLock-ESP32 rồi chạy face_ai.py serve'); return false; }; }
    } else sAi.style.display = 'none';
    if(j.cam) renderCam(j.cam);
    const ul = $('log'); ul.textContent = '';
    j.log.forEach(l => { const li = document.createElement('li'); li.textContent = l; ul.appendChild(li); });
  }catch(e){
    online(false);
    big('MẤT KẾT NỐI', 'c-warn');
  }
}
// Đổi sáng / tối
try{ if(localStorage.getItem('sl-theme') === 'light') document.documentElement.dataset.theme = 'light'; }catch(e){}
const sun = $('iconSun'), moon = $('iconMoon');
function renderTheme(){ const light = document.documentElement.dataset.theme === 'light'; sun.style.display = light ? 'none' : ''; moon.style.display = light ? '' : 'none'; }
$('themeBtn').onclick = () => { document.documentElement.dataset.theme = document.documentElement.dataset.theme === 'light' ? 'dark' : 'light'; try{ localStorage.setItem('sl-theme', document.documentElement.dataset.theme); }catch(e){} renderTheme(); };
renderTheme();
show(); refresh(); setInterval(refresh, 1000);
</script>
</body>
</html>
)rawliteral";
