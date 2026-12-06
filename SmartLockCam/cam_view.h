// TỰ ĐỘNG SINH TỪ web/ — KHÔNG SỬA TAY. Chạy: python3 web/generate_headers.py
const char VIEW_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="vi"><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SmartLock Camera</title>
<style>
html{background:#0b0d11}body{margin:0;padding:16px;font-family:system-ui,sans-serif;color:#e7ecf2;background:#0b0d11}
.wrap{max-width:660px;margin:0 auto}h1{font-size:16px;margin:0 0 12px}
img{display:block;width:100%;height:auto;border-radius:12px;border:1px solid #242c37;background:#151a21}
p{font-size:13px;color:#8a95a6;margin:10px 0 0}
</style></head><body><div class="wrap">
<h1>📷 SmartLock Camera</h1><img id="v" alt="Camera">
<p>Ảnh tự làm mới mỗi 0.5 giây. Máy chủ AI lấy ảnh từ /capture.</p>
</div><script>
const k = new URLSearchParams(location.search).get('key') || '';
const v = document.getElementById('v');
function next(){ v.src = '/capture?key=' + encodeURIComponent(k) + '&t=' + Date.now(); }
v.onload = () => setTimeout(next, 500); v.onerror = () => setTimeout(next, 2000); next();
</script></body></html>
)rawliteral";
