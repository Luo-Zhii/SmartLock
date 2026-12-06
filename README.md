# 🔐 SmartLock – Khóa cửa thông minh có Camera AI nhận diện khuôn mặt (ESP32 + ESP32-CAM) · Bản final

Đề tài IoT của **Nhóm 08** (Đại học Thăng Long, môn Internet of Things, GVHD Vũ Minh Thoại): **Khóa cửa thông minh kết hợp nhập mật khẩu (PIN Code) trên Web**, trọng tâm là *bảo mật & xử lý chuỗi*.

| MSSV | Họ tên |
|---|---|
| A49040 | Bùi Vũ Tuấn Anh |
| A48274 | Nguyễn Anh Đức |
| A48496 | Nguyễn Đức Duy |

Hệ thống gồm **3 phần, cả 3 đều bắt buộc**:

| Phần | Phần cứng | Làm gì |
|---|---|---|
| 📷 **Camera** | ESP32-CAM AI-Thinker (OV2640) | Mắt của khóa: cấp ảnh cho AI, **hình trực tiếp trước cửa** trên web, **tự chụp ảnh sự kiện** (người lạ, sai PIN, báo động, có người trước cửa, mở cửa) |
| 🤖 **Máy chủ AI** | Laptop (Python + OpenCV) | Nhận diện khuôn mặt bằng YuNet + SFace: người đã đăng ký nhìn camera là cửa mở, người lạ 3 lần trong 60 giây thì báo động |
| 🔒 **Khóa** | ESP32 DevKit V1 + relay, LED, còi, nút, PIR trên breadboard | Phát WiFi `SmartLock-ESP32`, web điều khiển có bàn phím PIN, kiểm chữ ký kết quả AI, đóng/mở chốt cửa |

Ba phần nói chuyện với nhau qua WiFi do khóa phát. **ESP32-CAM không có dây tín hiệu nối sang ESP32**, chỉ cần cấp nguồn 5V + GND: xem hình ở mục [ESP32-CAM: cắm dây & nạp code](#-esp32-cam-cắm-dây--nạp-code).

Mở cửa bằng **khuôn mặt** (hoặc mặt + PIN ở chế độ 2 lớp) hoặc bằng **PIN** trên điện thoại. Kết quả AI gửi về khóa được ký HMAC-SHA256 trên nonce dùng một lần nên không giả mạo được. Sai PIN nhiều lần thì tạm khóa và báo động; mọi sự kiện quan trọng đều có ảnh chụp từ camera để xem lại.

![Cắm dây ESP32-CAM](docs/esp32cam_noi_day.png)

> 📄 **Báo cáo:** [`Bao_cao_IOT_Nhom08_final.docx`](Bao_cao_IOT_Nhom08_final.docx) (bản PDF: [`Bao_cao_IOT_Nhom08_final.pdf`](Bao_cao_IOT_Nhom08_final.pdf)). **Mô tả hệ thống:** [`SmartLock_MoTa_HeThong.pdf`](SmartLock_MoTa_HeThong.pdf).
>
> 📘 **Hướng dẫn đầy đủ** gồm bảng cải tiến so với lần 1, chương AI nhận diện khuôn mặt, sơ đồ chân ESP32, cắm dây từng bước có kiểm tra, ảnh demo, giải thích code, bảo mật, 24 kịch bản kiểm thử và xử lý lỗi: mở file [`docs/SmartLock_HuongDan.html`](docs/SmartLock_HuongDan.html) bằng trình duyệt, nhấn **Ctrl+P** để lưu thành PDF.
>
> 🖥 **Xem thử giao diện không cần board:** mở [`docs/SmartLock_preview.html`](docs/SmartLock_preview.html). Trang này mô phỏng ESP32 ngay trong trình duyệt theo đúng luật của code (PIN mặc định `1234`, sai 3 lần bị tạm khóa, đổi PIN…). Thêm `?screen` vào cuối địa chỉ để xem chế độ `/screen`.

---

## Mục lục

- [Cải tiến so với bản lần 1](#-cải-tiến-so-với-bản-lần-1)
- [AI nhận diện khuôn mặt](#-ai-nhận-diện-khuôn-mặt)
- [ESP32-CAM: cắm dây & nạp code](#-esp32-cam-cắm-dây--nạp-code)
- [Tính năng](#-tính-năng)
- [Cấu trúc thư mục](#-cấu-trúc-thư-mục)
- [Linh kiện](#-linh-kiện)
- [Nối dây trên breadboard](#-nối-dây-trên-breadboard)
- [Cắm dây từng bước](#-cắm-dây-từng-bước)
- [Cài đặt & nạp code](#-cài-đặt--nạp-code)
- [Chạy trên Wokwi](#-chạy-trên-wokwi)
- [Sử dụng](#-sử-dụng)
- [Cơ chế quét của PIR](#-cơ-chế-quét-của-pir)
- [Cấu hình](#-cấu-hình)
- [Web API](#-web-api)
- [Bảo mật & xử lý chuỗi](#-bảo-mật--xử-lý-chuỗi)
- [Kiểm thử tự động trên máy tính](#-kiểm-thử-tự-động-trên-máy-tính)
- [Kiểm thử nhanh](#-kiểm-thử-nhanh)
- [Xử lý lỗi thường gặp](#-xử-lý-lỗi-thường-gặp)
- [Hạn chế & hướng phát triển](#-hạn-chế--hướng-phát-triển)
- [Mở tài liệu và bản xem trước HTML](#-mở-tài-liệu-và-bản-xem-trước-html)

---

## 🖥 Mở tài liệu và bản xem trước HTML

Hai file HTML trong `docs/` đã **tách khỏi ESP32** — mở trực tiếp bằng trình duyệt là chạy được, không cần board, không cần server, không cần Internet.

- **`docs/SmartLock_HuongDan.html`** — tài liệu hướng dẫn đầy đủ (cải tiến, AI, cắm dây, bảo mật, kiểm thử). Mở rồi nhấn `Ctrl+P` để lưu thành PDF.
- **`docs/SmartLock_preview.html`** — bản mô phỏng giao diện web khóa ngay trong trình duyệt (PIN mặc định `1234`). Thêm `?screen` vào cuối URL để xem chế độ `/screen`.

Cách mở trên Linux: double-click file trong trình quản lý file, hoặc chạy:

```bash
xdg-open docs/SmartLock_HuongDan.html
xdg-open docs/SmartLock_preview.html
```

> 🎨 **Giao diện web thật** nằm ở `web/index.html` + `web/cam.html` (nguồn nạp vào ESP32). Sửa chúng rồi chạy `python3 web/generate_headers.py` — xem mục [Cài đặt & nạp code](#-cài-đặt--nạp-code). `docs/SmartLock_preview.html` chỉ là bản xem thử độc lập, không cần board.

---

## 🚀 Cải tiến so với bản lần 1

Rà lại hồ sơ lần 1 (file `smartlock.ino` đã nộp, bản Wokwi, video demo) thấy các vấn đề sau. Bản final sửa hết và gộp về **một mã nguồn duy nhất**.

| # | Vấn đề ở bản lần 1 | Bản final |
|---|---|---|
| 1 | **Nhập sai PIN cũ ở `/changepin` không bị tính là lần sai**: dò được PIN 4 số qua đường đổi PIN trong khoảng 8–17 phút mà không bị chặn | PIN cũ sai tính là 1 lần sai, dùng chung bộ đếm với `/unlock` |
| 2 | Số lần sai và trạng thái tạm khóa chỉ nằm trong RAM: rút điện là thử tiếp được | Lưu vào flash (NVS). Khởi động lại khi đang tạm khóa thì bị tạm khóa lại từ đầu |
| 3 | PIN lưu dạng chữ thường trong flash | Chỉ lưu `SHA-256(salt + PIN)`, salt 16 byte ngẫu nhiên, lặp 1000 vòng. Board đang chạy bản cũ tự chuyển PIN sang dạng băm |
| 4 | So sánh chuỗi thoát sớm khi khác độ dài | So 2 mã băm 32 byte bằng XOR, không lộ độ dài PIN |
| 5 | Tạm khóa luôn 30 giây | Tăng dần 30s → 60s → 120s → 240s → 480s, về 30s sau khi nhập đúng |
| 6 | Cho giữ PIN mặc định, cho đặt PIN dễ đoán | Từ chối `0000`, `1111`, `1234`, `4321`, `345678`…; PIN mới phải khác PIN cũ; web cảnh báo khi còn dùng PIN mặc định |
| 7 | Nháy LED bằng `delay()` (0.5–0.7 giây), web và nút bị treo trong lúc nháy | Nháy theo `millis()` trong `updateLeds()`, không chặn |
| 8 | JSON ghép chuỗi thô, nhật ký vẽ bằng `innerHTML` | `jsonStr()` escape chuỗi, nhật ký vẽ bằng `textContent` |
| 9 | Hai bản code lệch nhau (file nộp: PIR "đứng 8 giây", giao diện cũ; Wokwi/video: PIR "3 lần trong 15 giây", giao diện mới) | Một bản duy nhất, theo bản chạy trong video |
| 10 | Wokwi có thêm **LED vàng** riêng cho "có người / đang tạm khóa", nhưng trùng vai trò với LED đỏ | **Bỏ hẳn LED vàng** khỏi mạch, chân GPIO và code: báo động chỉ dùng LED đỏ + còi + relay 2 |
| 11 | In trạng thái PIR ra Serial mỗi 500ms | Chỉ in khi bật `DEBUG_PIR` |
| 12 | Chống dội nút nhận ngay sườn đầu: xung nhiễu 5ms trên dây nút EXIT cũng mở cửa (tìm ra khi chạy kiểm thử tự động) | Tín hiệu phải giữ yên đủ 50ms mới tính là một lần bấm |
| 13 | Chỉ mở bằng PIN | **Thêm AI nhận diện khuôn mặt** qua ESP32-CAM + máy chủ AI, kết quả ký HMAC (xem mục dưới) |

Giao diện web thêm: dòng "Còn N lần thử", đếm ngược dạng phút:giây khi bị tạm khóa lâu, chấm "Trực tuyến / Mất kết nối", ô nhập chữ 16px (iPhone không tự phóng to), nút cao tối thiểu 46px.

Bản final đã biên dịch bằng Arduino CLI với esp32 core **3.3.12**, bật `--warnings all`, không có cảnh báo: code khóa chiếm **73%** flash, **14%** RAM; code ESP32-CAM (board AI Thinker ESP32-CAM) chiếm **32%** flash, **18%** RAM. Số liệu này đo trước khi thêm hình trực tiếp + ảnh sự kiện (03/12); phần camera mới chưa biên dịch lại và chưa chạy trên mạch thật.

## 🤖 AI nhận diện khuôn mặt

```
ESP32-CAM 192.168.4.50 ──ảnh JPEG──► Máy chủ AI (laptop) ──kết quả ký HMAC──► Khóa ESP32 192.168.4.1
  chụp ảnh /capture                  YuNet tìm mặt                          kiểm chữ ký
  ảnh sự kiện /event                 SFace → vector 128 chiều               mở cửa / báo động
        ▲    │                       cosine ≥ 0.363 = người quen                 │
        │    └──── hình trực tiếp + ảnh sự kiện ──► Điện thoại ◄── web ──────────┤
        └──────────── lệnh chụp ảnh sự kiện (camera hỏi /cam/poll mỗi 0.5s) ─────┘
```

Tất cả dùng chung WiFi `SmartLock-ESP32` do khóa phát, không cần router hay Internet. AI chạy trên laptop chứ không chạy trên ESP32-CAM vì mô hình SFace ~37MB lớn hơn nhiều so với bộ nhớ của ESP32-CAM, và ví dụ camera của esp32 core 3.x không còn mã nhận diện mặt.

**Luồng nhận diện:** máy chủ AI lấy ảnh mỗi 0.3 giây → YuNet tìm mặt + 5 điểm mốc → căn thẳng, cắt 112×112 → SFace tính vector 128 chiều → so cosine với người đã đăng ký. Cùng một người ở **3 ảnh liên tiếp** mới báo mở; người lạ ở **5 ảnh liên tiếp** mới báo người lạ.

**Báo kết quả an toàn:** máy chủ AI xin khóa một nonce 128 bit (`GET /face/nonce`, sống 10 giây, dùng 1 lần), gửi `POST /face` kèm `sig = HMAC-SHA256(FACE_SECRET, nonce|event|name)`. Khóa tự tính lại và so thời gian cố định. Không có bí mật thì không ký được; gửi lại gói cũ thì nonce đã bị xóa.

| Hằng số (`smartlock.ino`) | Mặc định | Ý nghĩa |
|---|---|---|
| `USE_FACE_AI` | `true` | Tắt/bật các đường `/face*` |
| `FACE_SECRET` | `"nhom08-doi-chuoi-bi-mat-nay"` | Phải giống `lock_secret` trong `ai_server/config.json`. **Đổi trước khi dùng thật** |
| `FACE_2FA` | `false` | `true`: nhận diện đúng rồi phải nhập đúng PIN trong 30 giây (xác thực 2 lớp) |
| `FACE_UNKNOWN_ALARM` | `3` | Người lạ 3 lần trong 60 giây (cửa đang khóa) thì báo động |

**Chạy (khuyên dùng: chế độ `serve`):**

1. Nạp và cắm nguồn cho ESP32-CAM theo mục [ESP32-CAM: cắm dây & nạp code](#-esp32-cam-cắm-dây--nạp-code). Thử: `http://192.168.4.50/?key=nhom08-cam-key`.
2. Laptop vào WiFi `SmartLock-ESP32`, rồi cài và chạy máy chủ AI:
   ```bash
   cd ai_server
   ./setup.sh                                  # lần đầu: tạo .venv, cài thư viện, tải mô hình
   ./run.sh                                    # = python face_ai.py serve (trang nạp mặt + quét theo yêu cầu)
   ```
   - **Windows**: chạy `setup.bat` rồi `run.bat`.
   - Trang nạp khuôn mặt: mở `http://<IP máy chạy AI>:8080/enroll` (từ web khóa, nút **➕ Thêm khuôn mặt** dẫn thẳng tới đây).
   - Máy chủ AI cứ 0,5 giây hỏi khóa `GET /face/ping`; chỉ khi khóa báo có yêu cầu quét (`scan > 0`, từ PIR hoặc nút "Quét mặt") nó mới chụp ảnh, nhận diện và gửi kết quả có chữ ký về khóa.

**Các lệnh khác của `face_ai.py`:**

```bash
python face_ai.py enroll-cam --name Duy       # chụp 15 ảnh từ ESP32-CAM để học mặt "Duy"
python face_ai.py enroll                      # học từ ảnh có sẵn trong ai_server/faces/<Tên>/*.jpg
python face_ai.py check anh.jpg               # thử nhận diện 1 ảnh, lưu anh_ketqua.jpg
python face_ai.py run --show                  # chế độ cũ: quét liên tục, mở cửa sổ xem camera
python face_ai.py set-admin                   # đổi tài khoản / mật khẩu admin (bắt buộc trước khi dùng thật)
```

> 🔐 **Đăng nhập admin để thêm mặt:** trang `/enroll` chỉ mở khi đã đăng nhập. Tài khoản mặc định **`admin` / `SmartLock@08`** (đổi bằng `python face_ai.py set-admin`, mật khẩu lưu dạng băm PBKDF2). Người không phải admin chỉ **quét mặt để mở cửa**, không thêm/xóa được khuôn mặt.

**Đã chạy thử trên máy tính** (phần nhận diện, camera giả + khóa giả, ảnh mẫu của OpenCV có xoay/đổi sáng): người đã đăng ký đạt cosine 0.867–0.964 (6/6 đúng), người lạ 0.110–0.171 (8/8 đúng); gói tin phát lại, sai chữ ký, đổi tên, tên chứa HTML đều bị từ chối; HMAC của C++ và Python khớp nhau; tốc độ ~35ms/ảnh 640×480 trên Core i5-1035G1. **Chưa chạy trên ESP32-CAM thật.**

## 📷 ESP32-CAM: cắm dây & nạp code

### Khi chạy: chỉ cắm nguồn

ESP32-CAM **không nối dây tín hiệu nào sang ESP32 khóa**. Nó tự vào WiFi `SmartLock-ESP32` với IP cố định `192.168.4.50`; khóa, máy chủ AI và điện thoại lấy ảnh qua WiFi.

![Cắm dây ESP32-CAM khi chạy](docs/esp32cam_noi_day.png)

| Cách | Cắm gì | Ghi chú |
|---|---|---|
| **A (khuyên dùng)** | ESP32-CAM cắm chồng lên đế **ESP32-CAM-MB**, cáp micro USB từ đế vào **cốc sạc 5V/2A** (hoặc pin dự phòng) | Không cần dây nào khác. Đế MB cũng là mạch nạp code |
| **B** | Chân **5V** của ESP32-CAM → thanh **+** breadboard, chân **GND** → thanh **−** | Thanh + phải là nguồn 5V/2A rời (module nguồn breadboard); thanh − nối chung GND với ESP32 khóa |

- **Không** cấp từ chân `3V3` của ESP32, **không** dùng chân `VCC` của ESP32-CAM làm đầu vào, **không** lấy chung một cổng USB laptop với ESP32 khóa: camera + WiFi kéo ~300mA, sụt áp là ESP32-CAM khởi động lại (`Brownout detector`).
- Chân in trên từng hãng có thể đổi chỗ: luôn dò theo **chữ in cạnh chân** (`5V`, `GND`).
- Gắn camera cao ~1,5 m, ngay cạnh cửa, mặt người cách 0,5–1,5 m, tránh đèn/cửa sổ phía sau lưng người (ngược sáng). Trời tối bấm nút **💡 Đèn** trên web để bật đèn flash GPIO4.

### Nạp code (một lần)

![Nạp code ESP32-CAM](docs/esp32cam_nap_code.png)

1. Arduino IDE: board **AI Thinker ESP32-CAM**, *PSRAM: Enabled*. Mở `SmartLockCam/SmartLockCam.ino`. Không cần thư viện ngoài (`esp_camera`, `HTTPClient` có sẵn trong gói esp32).
2. **Đế ESP32-CAM-MB:** cắm cáp micro USB (loại có dữ liệu) vào laptop, chọn cổng, Upload. Treo ở `Connecting....` thì giữ nút **IO0** trên đế, bấm nhả **RST**, rồi thả IO0.
3. **Mạch USB-TTL** (nếu không có đế MB):

   | USB-TTL | ESP32-CAM | Ghi chú |
   |---|---|---|
   | 5V | 5V | Nguồn |
   | GND | GND | |
   | TX | U0R (GPIO3) | Nối chéo |
   | RX | U0T (GPIO1) | Nối chéo |
   | — | IO0 → GND | Chỉ khi nạp; nạp xong rút dây này rồi bấm RST |

   Gạt jumper của mạch USB-TTL sang 3.3V (mức tín hiệu).
4. Nạp xong bấm RST, Serial Monitor 115200 in `Camera: http://192.168.4.50/?key=nhom08-cam-key`. Bật khóa ESP32 trước hoặc sau đều được: camera tự kết nối lại mỗi 5 giây.

**Kiểm tra đã cắm đúng:** trang khóa `http://192.168.4.1` có khung **📷 Camera trước cửa** với chấm xanh "Trực tuyến" và hình trực tiếp; nhật ký có dòng "Camera ESP32-CAM đã kết nối".

### Camera dùng vào đâu

| Việc | Cách làm |
|---|---|
| **Nhận diện khuôn mặt** | Máy chủ AI lấy `/capture` mỗi 0.3 giây → người quen mở cửa, người lạ báo động |
| **Hình trực tiếp trên web** | Khung "📷 Camera trước cửa" trên trang khóa (cả trang `/screen` gắn ở cửa, để người đứng ngoài canh mặt vào khung hình) |
| **Ảnh sự kiện** | Khóa đánh số sự kiện, camera hỏi `GET /cam/poll` mỗi 0.5 giây rồi chụp và giữ 8 ảnh gần nhất trong PSRAM. Web hiện 6 ảnh mới nhất, bấm vào để xem cỡ lớn |
| **Đèn flash** | Nút 💡 Đèn trên web bật/tắt LED GPIO4 khi trời tối |

Sự kiện được chụp: **người lạ** trước camera, **sai PIN**, **báo động**, **PIR thấy người đến** khi cửa đang khóa, **mở cửa** bằng khuôn mặt (ghi tên) hoặc bằng PIN.

## ✨ Tính năng

| Tính năng | Mô tả |
|---|---|
| Bàn phím số trên Web | Nhập PIN trên điện thoại. Màn hình chỉ hiện dấu `●`, PIN được gửi bằng POST |
| Màn hình trên Web (thay OLED) | Màn hình ảo hiện LOCKED / OPEN / WAIT / ALARM, thông báo, trạng thái người và báo động. Trang `/screen` hiển thị toàn màn hình để gắn điện thoại hoặc tablet cũ ở cửa |
| Mở / khóa bằng relay | Relay kênh 1 là chốt khóa. Tự khóa lại sau 5 giây |
| Còi + LED báo trạng thái | LED xanh nháy khi PIN đúng, LED đỏ nháy khi sai. Khi báo động: còi kêu "bíp - bíp", LED đỏ nháy nhanh + relay 2 đóng |
| Chống dò mật khẩu | Sai 3 lần (ở bàn phím hoặc ô PIN cũ) thì tạm khóa, thời gian tăng dần tới 8 phút, kèm báo động 15 giây. Rút điện không xóa được bộ đếm |
| PIN băm có salt | Flash chỉ chứa salt + SHA-256, không có PIN gốc |
| Đổi PIN | Phải nhập đúng PIN cũ, PIN mới không được dễ đoán. Mất điện không mất |
| Nhật ký | 8 sự kiện gần nhất hiển thị trên web và in ra Serial |
| *(Tùy chọn)* Nút EXIT / LOCK | EXIT mở cửa từ trong nhà. LOCK khóa ngay và tắt báo động |
| *(Tùy chọn)* Còi buzzer | Kêu "bíp - bíp" khi báo động (chân D25) |
| **AI nhận diện khuôn mặt** | ESP32-CAM + máy chủ AI: người quen nhìn camera là mở (hoặc mặt + PIN), người lạ 3 lần/60 giây thì báo động. Web có ô "🤖 Camera AI" |
| **📷 Hình trực tiếp trước cửa** | Trang khóa có khung camera tự làm mới, chấm trạng thái camera, nút bật đèn flash |
| **📸 Ảnh sự kiện** | Người lạ, sai PIN, báo động, có người đến, mở cửa đều được ESP32-CAM chụp lại; web hiện 6 ảnh gần nhất |
| *(Tùy chọn)* Cảm biến người | PIR chỉ **đánh thức camera** để quét mặt khi có người đến (cửa đang khóa); PIR **không** tự báo động |

## 📁 Cấu trúc thư mục

```
.
├── SmartLock/
│   ├── smartlock.ino            # Mã nguồn Arduino cho khóa ESP32 (không cần thư viện ngoài)
│   └── web_ui.h                 # TỰ SINH từ web/index.html (chạy python3 web/generate_headers.py)
├── SmartLockCam/
│   ├── SmartLockCam.ino         # Mã nguồn ESP32-CAM: ảnh cho AI + web, chụp ảnh sự kiện theo lệnh của khóa
│   └── cam_view.h               # TỰ SINH từ web/cam.html
├── web/                         # Web UI (HTML gốc, đã tách khỏi .ino)
│   ├── index.html               # Giao diện web khóa (dùng cho trang / và /screen)
│   ├── cam.html                 # Trang xem camera của ESP32-CAM
│   └── generate_headers.py      # Tự sinh web_ui.h + cam_view.h từ 2 file .html trên
├── docs/
│   ├── esp32cam_noi_day.png     # Hình cắm dây ESP32-CAM khi chạy (chỉ nguồn 5V + GND)
│   ├── esp32cam_nap_code.png    # Hình nạp code ESP32-CAM (đế MB hoặc USB-TTL)
│   ├── SmartLock_HuongDan.html  # Tài liệu hướng dẫn + báo cáo cải tiến (xuất được PDF)
│   └── SmartLock_preview.html   # Xem thử giao diện web, mô phỏng trong trình duyệt (có nút giả lập camera AI)
├── ai_server/
│   ├── face_ai.py               # Máy chủ AI: serve (trang nạp mặt + quét theo yêu cầu), enroll, enroll-cam, check, run, set-admin
│   ├── config.json              # Địa chỉ camera, khóa, chuỗi bí mật, ngưỡng, tài khoản admin
│   ├── requirements.txt         # opencv-python-headless, numpy, requests, flask
│   ├── setup.sh / run.sh        # Cài + chạy (Linux/macOS); setup.bat / run.bat (Windows)
│   ├── download_models.py       # Tải lại mô hình nếu mất
│   ├── templates/               # login.html + enroll.html (đăng nhập admin + nạp khuôn mặt)
│   ├── models/                  # YuNet + SFace (OpenCV Zoo)
│   └── faces/                   # Ảnh đăng ký: faces/<Tên>/*.jpg
├── wokwi/
│   ├── sketch.ino               # Cùng mã nguồn, bật #define WOKWI_SIM (mạng Wokwi-GUEST, 3 nút giả lập AI Cam + lệnh face)
│   ├── web_ui.h                 # TỰ SINH từ web/index.html
│   ├── kiem_tra_noi_day.py      # Kiểm tra sơ đồ Wokwi khớp chân trong code (python3, không cần thư viện)
│   ├── diagram.json             # Sơ đồ Wokwi (đã bỏ LED vàng, có 3 nút giả lập AI Cam)
│   └── wokwi-project.txt
├── kiem_thu/                    # Kiểm thử tự động trên máy tính: chạy chính smartlock.ino với bộ giả Arduino
│   ├── chay_tat_ca.sh           # Chạy tất cả (Linux/WSL: python3, g++, libssl-dev)
│   ├── test_firmware.py         # Kiểm tra logic khóa (90+ mục, gồm PIR chỉ quét mặt, không còn LED vàng)
│   ├── cam_test.cpp             # Kiểm tra firmware ESP32-CAM + 16 chân camera
│   ├── test_ai_auth.py          # Kiểm tra xác thực admin của máy chủ AI (TC39)
│   ├── ui_real.js + bridge.py   # Kiểm tra giao diện web thật trong trình duyệt
│   └── harness.cpp, build.sh, mock/, mock_cam/
├── SmartLock_MoTa_HeThong.pdf   # Mô tả hệ thống (bản in của hướng dẫn, không gồm phụ lục mã nguồn)
├── Bao_cao_IOT_Nhom08_final.docx / .pdf   # Báo cáo bài tập lớn
└── README.md
```

> 💡 **Sửa giao diện web:** sửa `web/index.html` (khóa) hoặc `web/cam.html` (camera) rồi chạy `python3 web/generate_headers.py` để cập nhật `web_ui.h` / `cam_view.h` trước khi nạp lại code.

## 🧰 Linh kiện

| Linh kiện | Mức | SL | Vai trò |
|---|---|---|---|
| ESP32-CAM AI-Thinker (OV2640) | bắt buộc | 1 | Camera trước cửa: nhận diện mặt, hình trực tiếp, ảnh sự kiện |
| Đế nạp ESP32-CAM-MB + cáp micro USB + cốc sạc 5V/2A | bắt buộc | 1 | Nạp code và cấp nguồn riêng cho camera |
| Laptop chạy Python 3.9+ | bắt buộc | 1 | Máy chủ AI nhận diện khuôn mặt |
| ESP32 DevKit V1 + cáp Micro USB | bắt buộc | 1 | Bộ xử lý, phát WiFi, chạy Web Server |
| Relay 2 kênh 5V | bắt buộc | 1 | CH1: chốt khóa · CH2: đầu ra báo động |
| LED đỏ + điện trở 220Ω | bắt buộc | 1 + 1 | Đang khóa, sai PIN, báo động |
| LED xanh + điện trở 220Ω | bắt buộc | 1 + 1 | Đã mở, PIN đúng |
| Breadboard (830 lỗ, hoặc 2 board 400 lỗ) | bắt buộc | 1 | Cắm ESP32, LED, điện trở, nút |
| Dây cắm M-M | bắt buộc | 10–20 | Nối giữa các hàng trên breadboard |
| Dây Dupont M-F | bắt buộc | 4–7 | Nối breadboard tới module có chân đực (Relay, PIR) |
| Nút nhấn | tùy chọn | 2 | EXIT, LOCK |
| Còi buzzer (loại nhỏ, ≤ 20mA) | tùy chọn | 1 | Kêu "bíp - bíp" khi báo động |
| PIR HC-SR501 | tùy chọn | 1 | Phát hiện người lảng vảng trước cửa đang khóa |

Không dùng: OLED, DHT11, quang trở, chiết áp.

## 🔌 Nối dây trên breadboard

### Cách bố trí

1. **Cắm ESP32**: cắm ESP32 vắt ngang rãnh giữa breadboard, mỗi hàng chân nằm một bên. ESP32 DevKit V1 khá rộng, nếu một bên chỉ còn 1 lỗ trống thì ghép 2 breadboard cạnh nhau, mỗi hàng chân ESP32 cắm lên một board.
2. **LED + điện trở**: cắm điện trở 220Ω từ hàng của chân GPIO sang một hàng trống, cắm **chân dài (+)** của LED vào hàng đó, **chân ngắn (−)** sang hàng của chân GND phụ (hoặc nối dây M-M về chân đó).
3. **GND phụ**: ESP32 chỉ có 2 chân GND, nên code đặt thêm một số GPIO ở mức `LOW` để làm GND riêng cho từng LED, nút nhấn và PIR. Cách này chỉ dùng cho tải dưới 20mA: LED khoảng 6mA, nút khoảng 0.07mA, PIR dưới 0.1mA. **Không** dùng cho relay hay còi (còi nối vào GND thật).
4. **Thanh nguồn**: kéo chân **VIN** ra thanh `+` và chân **GND** ra thanh `−` của breadboard. Relay và PIR cùng lấy nguồn 5V từ thanh `+`, relay và còi lấy GND từ thanh `−`.
5. **Nút nhấn**: cắm nút vắt ngang rãnh giữa, dùng 2 chân **chéo nhau** nối tới GPIO và GND phụ.

### Sơ đồ chân (ESP32 DevKit V1 30 chân, mặt chip quay lên, USB quay xuống)

```
                                 ┌──────────────┐
                                 │ ESP-WROOM-32 │
                            EN   ┤              ├ D23  ◄ LED đỏ (+) qua 220Ω
                            VP   ┤              ├ D22  ◄ LED đỏ (−) [GND phụ]
                            VN   ┤              ├ TX0 
                            D34  ┤              ├ RX0 
       PIR OUT (tùy chọn) ► D35  ┤              ├ D21 
          Nút EXIT chân 1 ► D32  ┤              ├ D19  ◄ LED xanh (−) [GND phụ]
Nút EXIT chân 2 [GND phụ] ► D33  ┤              ├ D18  ◄ LED xanh (+) qua 220Ω
           Còi buzzer (+) ► D25  ┤              ├ D5  
                Relay IN1 ► D26  ┤              ├ D17 
                Relay IN2 ► D27  ┤              ├ D16 
Nút LOCK chân 2 [GND phụ] ► D14  ┤              ├ D4   ◄ PIR GND [GND phụ]
                            D12  ┤              ├ D2  
          Nút LOCK chân 1 ► D13  ┤              ├ D15 
                Relay GND ► GND  ┤              ├ GND  ◄ Còi (−)
    Relay VCC (+ PIR VCC) ► VIN  ┤              ├ 3V3  
                                 └────[USB]─────┘
```

> Board 38 chân có thứ tự chân khác. Luôn cắm theo **nhãn in trên board** (`D17` = GPIO17, `D16` = GPIO16).

### Bảng nối dây

| Linh kiện | Chân linh kiện | Chân ESP32 | Dây |
|---|---|---|---|
| **Relay** | VCC · GND · IN1 · IN2 | VIN *(thanh +)* · GND *(thanh −)* · D26 · D27 | 4 × M-F |
| **LED đỏ** | (+) qua 220Ω · (−) | D23 · D22 *(GND phụ)* | Cắm trên breadboard / M-M |
| **LED xanh** | (+) qua 220Ω · (−) | D18 · D19 *(GND phụ)* | Cắm trên breadboard / M-M |
| Nút EXIT | 2 chân chéo nhau | D32 · D33 *(GND phụ)* | Cắm trên breadboard / M-M |
| Nút LOCK | 2 chân chéo nhau | D13 · D14 *(GND phụ)* | Cắm trên breadboard / M-M |
| Còi buzzer | (+) · (−) | D25 · GND *(thanh −)* | Cắm trên breadboard / M-M |
| PIR | VCC · GND · OUT | VIN *(thanh +)* · D4 *(GND phụ)* · D35 | 3 × M-F |

Quy tắc: linh kiện có chân trần (LED, điện trở, nút, còi) cắm thẳng lên breadboard, nối bằng dây M-M. Module có chân đực (Relay, PIR) nối bằng dây M-F.

## 🪛 Cắm dây từng bước

**Nạp code trước khi cắm dây.** Mỗi bước làm theo thứ tự: rút USB → cắm dây → cắm USB → kiểm tra.

| Bước | Việc làm | Kiểm tra |
|---|---|---|
| 0 | Cắm ESP32 lên breadboard, mặt chip lên, USB quay về phía mình. Nạp code, mở web | Web hiện `LOCKED` và khung cảnh báo "đang dùng PIN mặc định" |
| 1 | **LED đỏ**: D23 → điện trở 220Ω → chân dài, chân ngắn → D22 | LED đỏ sáng. Nhập sai PIN thì nháy 3 lần |
| 2 | **LED xanh**: D18 → điện trở 220Ω → chân dài, chân ngắn → D19 | Nhập `1234` thì LED xanh nháy rồi sáng, sau 5 giây tắt |
| 3 | **Relay**: VCC → thanh + (VIN), GND → thanh − (GND), IN1 → D26, IN2 → D27 | Mở khóa thì relay 1 kêu "tách". Sai 3 lần thì relay 2 đóng 15 giây |
| 4 | **ESP32-CAM**: đã nạp `SmartLockCam.ino`, cắm lên đế MB + cốc sạc 5V/2A riêng (hoặc 5V/GND vào nguồn rời). **Không nối dây nào sang ESP32 khóa** ([hình](docs/esp32cam_noi_day.png)) | Web có hình trực tiếp, chấm camera xanh. Nhập sai PIN thì có ảnh "Sai PIN" |
| 5 | **Máy chủ AI**: laptop vào WiFi `SmartLock-ESP32`, `cd ai_server && ./run.sh` (chế độ serve) | Ô "🤖 Camera AI: trực tuyến". Người đã đăng ký nhìn camera thì cửa mở; mở `/enroll` để thêm mặt (cần đăng nhập admin) |
| 6 | *(tùy chọn)* **Nút**: EXIT → D32 / D33, LOCK → D13 / D14 (chân chéo) | EXIT mở khóa. LOCK khóa và tắt báo động |
| 7 | *(tùy chọn)* **Còi buzzer**: (+) → D25, (−) → thanh − (GND) | Nhập sai 3 lần thì còi kêu "bíp - bíp" trong lúc báo động |
| 8 | *(tùy chọn)* **PIR**: VCC → thanh + (VIN), GND → D4, OUT → D35 | Sau 30 giây khởi động, vẫy tay thì khóa yêu cầu camera quét mặt (chụp ảnh "Có người"). PIR không tự báo động |
| 9 | Rà lại toàn bộ breadboard | Không có chân linh kiện nào cắm nhầm hàng hoặc chạm sang hàng bên cạnh |

> ⚠️ Các lỗ trong cùng một hàng 5 lỗ được nối thông với nhau, đừng cắm 2 chân của cùng một linh kiện vào cùng hàng. Còi nối vào GND thật. Không cắm vào TX0/RX0/D12.

## 🛠 Cài đặt & nạp code

1. Cài **Arduino IDE 2.x**.
2. Vào *File → Preferences → Additional boards manager URLs* và thêm đường dẫn:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Vào *Boards Manager*, cài **esp32** của **Espressif Systems**. **Không cần cài thư viện nào** (`WiFi`, `WebServer`, `Preferences`, `mbedtls` có sẵn trong gói board).
4. Mở `SmartLock/smartlock.ino`, chọn board **ESP32 Dev Module** và chọn đúng cổng.
5. Bấm **Upload**. Nếu báo lỗi `Failed to connect`, hãy giữ nút **BOOT** cho đến khi thấy chữ `Writing...`.
6. Mở Serial Monitor ở **115200 baud** rồi bấm **EN**.
7. Nạp `SmartLockCam/SmartLockCam.ino` cho ESP32-CAM theo mục [ESP32-CAM: cắm dây & nạp code](#-esp32-cam-cắm-dây--nạp-code), rồi chạy máy chủ AI theo mục [AI nhận diện khuôn mặt](#-ai-nhận-diện-khuôn-mặt).

> 🎨 **Sửa giao diện web:** mở `web/index.html` (khóa) hoặc `web/cam.html` (camera) để sửa, rồi chạy `python3 web/generate_headers.py` — script tự cập nhật `SmartLock/web_ui.h`, `SmartLockCam/cam_view.h` và `wokwi/web_ui.h`. Nạp lại code (bước 5 hoặc 7) là thấy giao diện mới.

Driver: Windows cần cài CP210x hoặc CH340. Linux chạy lệnh `sudo usermod -aG dialout $USER` rồi đăng nhập lại.

**Board đã nạp bản lần 1:** không cần xóa flash. Lần khởi động đầu, code tự băm PIN cũ và xóa bản chữ thường; PIN vẫn giữ nguyên.

## 🧪 Chạy trên Wokwi

Dự án của nhóm: <https://wokwi.com/projects/478884353482184705>. Mở dự án, dán đè `wokwi/sketch.ino`, `wokwi/web_ui.h` và `wokwi/diagram.json` của bản final rồi bấm ▶. `sketch.ino` giống hệt `SmartLock/smartlock.ino`, chỉ bật dòng `#define WOKWI_SIM`.

**Giới hạn của Wokwi** (theo docs.wokwi.com): ESP32 mô phỏng chỉ có mạng `Wokwi-GUEST`; mở web của ESP32 cần Private Gateway (tài khoản trả phí, vào `http://localhost:9080`); không có ESP32-CAM. Vì vậy thử bằng **lệnh trong Serial Monitor**:

| Lệnh | Tác dụng |
|---|---|
| `pin 1234` | Nhập PIN như trên web |
| `lock` | Khóa ngay |
| `doipin 1234 2580` | Đổi PIN |
| `status` | In trạng thái khóa, tạm khóa, số lần sai, báo động, PIR, camera AI |
| `face Duy` / `face ?` / `face none` | *(chỉ bản Wokwi)* giả lập máy chủ AI nhận ra Duy / thấy người lạ / không thấy mặt |
| `scan` | Giả lập nút "Quét mặt" trên web |

Nút EXIT/LOCK, PIR (*Simulate motion*), LED, còi, relay thử trực tiếp trên Wokwi. Bản Wokwi chỉ chờ PIR 5 giây.

**AI Cam trên Wokwi** (Wokwi không có ESP32-CAM nên giả lập bằng 3 nút nhấn): nút **"AI: mat quen"** (D17) = máy chủ AI nhận ra người quen → mở cửa; **"AI: mat la"** (D16) = thấy mặt lạ → báo động; **"AI: khong co mat"** (D21) = không thấy mặt. Ba nút này tương đương 3 lệnh Serial ở bảng trên.

### Kiểm tra nối dây tự động

```bash
python wokwi/kiem_tra_noi_day.py          # thêm --bang để in danh sách dây
```

Script đọc `diagram.json` + hằng số chân trong `sketch.ino`, dựng mạng nối theo quy tắc breadboard và cấu tạo nút nhấn, rồi kiểm từng linh kiện (đúng chân, đúng cực LED, có trở 220Ω, nguồn 5V cho relay/PIR, còi đúng cực, không chập, không còn LED vàng). Sơ đồ bản final: **ĐẠT** (đã bỏ LED vàng). Sơ đồ Wokwi lần 1: 4 lỗi (LED vàng ngược cực, 2 trở 1kΩ).

### Lắp mạch thật giống hệt Wokwi (từng lỗ breadboard)

ESP32 đặt cạnh breadboard, nối vào lỗ bằng dây M-F. Cột 1–63, hàng a–e nửa trên, f–j nửa dưới.

| Linh kiện | Chân linh kiện cắm vào lỗ | Dây tới ESP32 |
|---|---|---|
| LED đỏ | C (−) **56b** · A (+) **57b** · trở 220Ω **57c↔63c** | **63e→D23** · **56e→D22** |
| LED xanh | C (−) **48b** · A (+) **49b** · trở 220Ω **49c↔55c** | **55e→D18** · **48e→D19** |
| Nút LOCK | vắt qua rãnh giữa: **13c, 15c, 13h, 15h** | **15a→D13** · **13j→D14** |
| Nút EXIT | vắt qua rãnh giữa: **22c, 24c, 22h, 24h** | **22j→D32** · **24a→D33** |
| Còi | (−) **35a** · (+) **36a** | (+)→**D25** · (−)→**GND** |
| Relay 1 / Relay 2 | VCC **1d** / **1c** · GND **4d** / **4c** | IN→**D26** / IN→**D27** · **1e→5V/VIN** · **4e→GND** |
| PIR | không cắm breadboard | VCC→**5V/VIN** · GND→**D4** · OUT→**D35** |

Nút nhấn nối 2 chân **chéo nhau** (cột 15 nửa trên với cột 13 nửa dưới) nên xoay nút 90° vẫn đúng.

## 📱 Sử dụng

1. Trên điện thoại, kết nối WiFi **`SmartLock-ESP32`**, mật khẩu **`12345678`**. Nên tắt 4G.
2. Mở **http://192.168.4.1** để thấy màn hình ảo, **hình camera trước cửa**, ảnh sự kiện và bàn phím. Lần đầu nhập PIN mặc định **`1234`**, rồi **đổi PIN ngay** ở mục "Đổi mã PIN".
3. *(Tùy chọn)* Trên một điện thoại hoặc tablet thứ 2 gắn ở cửa, mở **http://192.168.4.1/screen** để làm màn hình hiển thị (thay OLED).
4. *(Thêm khuôn mặt)* Bấm **➕ Thêm khuôn mặt** trên web khóa → trình duyệt mở trang `/enroll` của máy chủ AI. Đăng nhập tài khoản admin mặc định **`admin` / `SmartLock@08`** rồi chụp/tải ảnh để thêm người được mở cửa bằng khuôn mặt. Người không phải admin chỉ đứng trước camera để quét mặt.

| Trạng thái | LED đỏ | LED xanh | Còi | Relay 1 | Relay 2 | Màn hình web |
|---|---|---|---|---|---|---|
| Đang khóa | Sáng | Tắt | Tắt | Ngắt | Ngắt | LOCKED |
| PIN đúng | Tắt | Nháy → sáng | Tắt | Đóng | Ngắt | OPEN · Mời vào! |
| PIN sai | Nháy 3 lần | Tắt | Tắt | Ngắt | Ngắt | Sai PIN! 1/3 · Còn 2 lần thử |
| Tạm khóa (30s → 8 phút) | Nháy chậm | Tắt | Tắt | Ngắt | — | WAIT 25s / WAIT 1:59 |
| Báo động | **Nháy nhanh** | Tắt | **Bíp - bíp** | Ngắt | **Đóng** | ! ALARM ! |

**Tắt báo động:** nhập đúng PIN, bấm nút EXIT (mở cửa) hoặc nút LOCK, hoặc chờ báo động tự tắt sau 15 giây. Nút "Khóa ngay" trên web **không** tắt được báo động.

## 👁 Cơ chế quét của PIR

**Phần cứng (HC-SR501).** Cảm biến đo sự thay đổi tia hồng ngoại do thân nhiệt người di chuyển. Khi thấy chuyển động, chân OUT lên `HIGH` (3.3V) và giữ trong khoảng thời gian chỉnh bằng biến trở **Tx**, xong thì về `LOW`. Biến trở **Sx** chỉnh độ nhạy (tầm xa). Vừa cấp nguồn, PIR cần khoảng 30–60 giây để ổn định, trong lúc đó OUT có thể bật tắt lung tung.

**Phần mềm.** `loop()` gọi `readSensors()` mỗi vòng, tức là ESP32 đọc chân D35 hàng trăm lần mỗi giây (polling, không dùng ngắt):

```
30 giây đầu sau khi cấp điện ──► bỏ qua PIR (PIR_WARMUP_MS)

đọc D35 ──► vừa chuyển LOW → HIGH và cách lần quét trước ≥ 8 giây (SCAN_COOLDOWN_MS)?
              └─ có: ghi log "PIR: có người trước cửa", chụp ảnh "Có người"
                     nếu cửa đang khóa và máy chủ AI đang chạy
                       ──► YÊU CẦU CAMERA QUÉT MẶT (requestScan), KHÔNG báo động
```

PIR **chỉ đánh thức camera để quét mặt**, không tự báo động: mở cửa hay báo động đều do kết quả nhận diện của máy chủ AI quyết định (người quen → mở, người lạ → báo động). Chống nhiễu bằng `SCAN_COOLDOWN_MS` (8 giây): bắt đúng sườn LOW → HIGH và bỏ qua các lần quá gần nhau, nên người đi ngang (1 lần) chỉ kích hoạt một lần quét mặt. Giữa 2 lần vẫy phải đủ lâu để OUT kịp về `LOW` (vặn Tx hết ngược chiều kim đồng hồ, khoảng 3 giây).

## ⚙️ Cấu hình

Các hằng số ở đầu file `smartlock.ino`:

| Hằng số | Mặc định | Ý nghĩa |
|---|---|---|
| `AP_SSID` / `AP_PASS` | `SmartLock-ESP32` / `12345678` | Tên và mật khẩu WiFi do ESP32 phát |
| `DEFAULT_PIN` | `"1234"` | PIN dùng lần đầu (web cảnh báo cho tới khi đổi) |
| `USE_PIR` | `true` | Đổi thành `false` nếu không lắp PIR |
| `DEBUG_PIR` | `false` | `true` để in trạng thái PIR ra Serial mỗi 500ms |
| `RELAY_ACTIVE_LOW` | `true` | Đổi thành `false` nếu relay hoạt động ngược |
| `GND_PINS[]` | `22, 19, 33, 14, 4` | Các chân làm GND phụ |
| `MAX_FAILS` | `3` | Số lần được nhập sai trước khi tạm khóa |
| `LOCKOUT_MS` | `30000` | Thời gian tạm khóa lần đầu (ms) |
| `LOCKOUT_MAX_DOUBLINGS` | `4` | Số lần nhân đôi tối đa: 30s × 2⁴ = 480s |
| `AUTO_LOCK_MS` | `5000` | Thời gian chờ trước khi tự khóa lại (ms) |
| `ALARM_MS` | `15000` | Thời gian báo động (ms) |
| `PIR_WARMUP_MS` | `30000` | Bỏ qua PIR lúc mới cấp điện (bản `WOKWI_SIM`: `5000`) |
| `PIN_HASH_ROUNDS` | `1000` | Số vòng băm SHA-256 |
| `BUZZER_FREQ` | `2000` | Tần số còi (Hz) |
| `SCREEN_MSG_MS` | `4000` | Thời gian thông báo ngắn hiện trên màn hình web (ms) |

## 🌐 Web API

| Đường dẫn | Phương thức | Tham số | Chức năng |
|---|---|---|---|
| `/` | GET | — | Màn hình ảo + bàn phím |
| `/screen` | GET | — | Chỉ màn hình, toàn trang (thay OLED) |
| `/status` | GET | — | Trạng thái dạng JSON |
| `/unlock` | POST | `pin` | Kiểm tra PIN và mở khóa |
| `/lock` | POST | — | Khóa ngay (không tắt báo động) |
| `/changepin` | POST | `old`, `new` | Đổi PIN; PIN cũ sai tính là 1 lần sai |
| `/face/nonce` | GET | — | Cấp nonce dùng 1 lần cho máy chủ AI |
| `/face/ping` | GET | — | Máy chủ AI báo còn hoạt động |
| `/face` | POST | `event`, `name`, `score`, `sig` | Kết quả nhận diện có chữ ký HMAC |
| `/cam/poll` | GET | `key` | ESP32-CAM hỏi mỗi 0.5 giây; trả text `seq N` + các dòng `id tag` cần chụp |

Trên ESP32-CAM (`192.168.4.50`, đều cần `?key=`): `/capture` ảnh JPEG mới, `/event?i=N` ảnh sự kiện số N, `/flash?on=1` bật đèn, `/` trang xem camera; `/status` không cần key.

Trên máy chủ AI (`http://<IP máy chạy AI>:8080`): `/login` trang đăng nhập admin, `POST /api/login` (JSON `user`, `pass`), `POST /api/logout`, `/enroll` trang nạp mặt (cần phiên admin), `GET /api/people` danh sách người, `POST /api/enroll/upload` học từ ảnh tải lên, `POST /api/enroll/cam` học từ camera cửa, `DELETE /api/people/<tên>` xóa người. Mọi API `/api/*` trả `401` khi chưa đăng nhập admin.

Ví dụ phản hồi của `/status` (không bao giờ có PIN hay mã băm):

```json
{"locked":true,"lockout":0,"fails":1,"maxFails":3,"weakPin":true,"hasPir":true,"motion":false,
 "alarm":false,"msg":"Sai PIN! 1/3","ai":{"on":true,"online":true,"last":"Duy","ago":12,"need2fa":0},
 "cam":{"online":true,"src":"http://192.168.4.50","key":"nhom08-cam-key","ev":[{"i":3,"t":"sai-pin","ago":40}]},"log":["00:01:20 Sai PIN lần 1 (mở khóa)","00:00:00 Khóa cửa (khởi động)"]}
```

## 🛡 Bảo mật & xử lý chuỗi

| Biện pháp | Cách làm | Chống lại |
|---|---|---|
| Kiểm tra đầu vào | `isValidPin()`: chỉ nhận 4–8 ký tự, tất cả là chữ số | Dữ liệu rác, chuỗi quá dài |
| Chuẩn hóa chuỗi | `trim()` trước khi kiểm tra | Khoảng trắng thừa |
| Băm PIN có salt | Flash chỉ chứa salt 16 byte + SHA-256 lặp 1000 vòng | Đọc flash lấy PIN |
| So sánh thời gian cố định | `safeEquals()` XOR đủ 32 byte mã băm, không dừng sớm | Timing attack |
| Giới hạn số lần thử ở mọi đường vào | `registerFail()` dùng chung cho `/unlock` và `/changepin` | Brute-force qua đường đổi PIN |
| Tạm khóa tăng dần | 30s → 60s → 120s → 240s → 480s | Brute-force kéo dài |
| Bộ đếm sai lưu flash | `fails`, `lklv`, `lkon` trong NVS | Rút điện để xóa bộ đếm |
| Chặn PIN yếu | `isWeakPin()` + cảnh báo PIN mặc định | Đoán PIN trong vài lần đầu |
| Gửi PIN bằng POST | PIN nằm trong body, không nằm trên URL | Lộ PIN qua lịch sử trình duyệt |
| Kiểm tra ở server | Chỉ ESP32 kiểm tra PIN | Đọc mã nguồn trang web để lấy PIN |
| Đầu ra an toàn | `jsonStr()` escape chuỗi, web dùng `textContent` | Hỏng JSON, chèn HTML |
| Báo động người lạ | Máy chủ AI thấy mặt lạ khi cửa khóa | Rình trước cửa, đột nhập |
| Phân quyền tắt báo động | Chỉ PIN đúng hoặc nút EXIT/LOCK trong nhà tắt được | Kẻ gian vào được WiFi rồi tắt báo động |
| Tự khóa lại | Khóa sau 5 giây | Quên khóa cửa |
| Xác thực kết quả AI | HMAC-SHA256 + nonce 128 bit dùng 1 lần, sống 10 giây | Giả lệnh "mở cửa", phát lại gói tin |
| Kiểm tra tên từ AI | `isValidName()`: 1–24 ký tự chữ không dấu, số, `_ - .` | Chèn mã vào nhật ký/web |
| Khóa truy cập camera | ESP32-CAM chỉ trả ảnh khi có `?key=` đúng; trang khóa đưa key cho trình duyệt đã vào WiFi của khóa | Thiết bị lạ dò thẳng camera mà không qua trang khóa |
| Lệnh chụp từ khóa | `/cam/poll` cần key, lệnh cũ hơn 3 giây bị bỏ | Ảnh chụp sai thời điểm |

Ước tính thời gian dò hết PIN qua `/unlock`:

| PIN | Bản lần 1 | Bản final |
|---|---|---|
| 4 số | ≈ 27,8 giờ (và chỉ 8–17 phút nếu đi qua `/changepin`) | ≈ 444 giờ ≈ **18,5 ngày** |
| 6 số | ≈ 115 ngày | ≈ **1.852 ngày ≈ 5 năm** |

Cách tính bản final: cứ 3 lần sai bị tạm khóa một lần; 4 lần đầu tốn 30 + 60 + 120 + 240 = 450 giây, từ lần thứ 5 mỗi lần 480 giây.

## 🤖 Kiểm thử tự động trên máy tính

Chạy **chính file `smartlock.ino`** trên máy tính với bộ giả Arduino (`kiem_thu/mock/`: `String`, `WebServer`, flash `Preferences` lưu ra file để mô phỏng mất điện, GPIO, `millis()`, `Serial`; SHA-256/HMAC qua OpenSSL), rồi gọi web, gõ lệnh Serial, tua thời gian, bấm nút, tạo xung PIR, khởi động lại và so mức từng chân.

```bash
sh kiem_thu/chay_tat_ca.sh
```

| Phần | Kết quả |
|---|---|
| Sơ đồ Wokwi (`kiem_tra_noi_day.py`) | đạt — đã bỏ LED vàng |
| Logic firmware khóa (`test_firmware.py`) | đạt — 90+ mục, gồm PIR chỉ quét mặt, không còn LED vàng |
| Giao diện web thật trong Chrome (`ui_real.js` + `bridge.py`, cả 320/375/768/1280px) | đạt |
| Firmware ESP32-CAM (`cam_test.cpp`) + 16 chân camera so với `camera_pins.h` chính thức | đạt, 16/16 khớp |
| Xác thực admin máy chủ AI (`test_ai_auth.py`) | đạt — chưa đăng nhập bị 401, sai 5 lần khóa đăng nhập |
| `face_ai.py` thật → firmware khóa thật (chỉ camera giả) | mở cửa cho người đã đăng ký, ghi nhận người lạ |

Kiểm thử này tìm ra và đã sửa lỗi chống dội nút nhấn (mục 12 ở bảng cải tiến). Nó chứng minh logic đúng; dòng điện, độ nhạy PIR, ảnh ESP32-CAM, sóng WiFi vẫn phải thử trên mạch thật.

## ✅ Kiểm thử nhanh

| # | Thao tác | Kết quả mong đợi |
|---|---|---|
| 1 | Nhập `1234` | Relay 1 kêu "tách", LED xanh nháy rồi sáng, web hiện OPEN |
| 2 | Chờ 5 giây | Tự khóa, LED đỏ sáng |
| 3 | Nhập sai 3 lần | Tạm khóa 30 giây, còi kêu, LED đỏ nháy nhanh, relay 2 đóng, web hiện ! ALARM ! |
| 4 | Đổi PIN, nhập sai PIN cũ 3 lần | Bị tạm khóa + báo động giống hệt bước 3 |
| 5 | Đang WAIT, rút điện rồi cắm lại | Vẫn bị tạm khóa |
| 6 | Sai 3 lần lần nữa sau khi hết tạm khóa | Lần này tạm khóa 60 giây |
| 7 | Đổi PIN mới thành `1111` hoặc `1234` | Bị từ chối "PIN mới quá dễ đoán" |
| 8 | Đổi PIN thành `2580`, rút điện rồi cắm lại | `2580` mở được, `1234` bị từ chối, khung cảnh báo PIN mặc định biến mất |
| 9 | Đang khóa, vẫy tay trước PIR | Khóa yêu cầu camera quét mặt (PIR không tự báo động); người lạ mới báo động |
| 10 | Đang báo động, bấm "Khóa ngay" trên web | Báo động vẫn tiếp tục |
| 11 | Thành viên đã đăng ký nhìn vào ESP32-CAM | Cửa mở trong khoảng 1–2 giây, web "Xin chào Duy! Mời vào", có ảnh sự kiện ghi tên |
| 12 | Người lạ đứng trước camera 3 lần trong 60 giây | Báo động, ảnh "Người lạ" + "Báo động" hiện trên web |
| 14 | Mở trang khóa | Khung "📷 Camera trước cửa" có hình trực tiếp, chấm xanh "Trực tuyến" |
| 15 | Nhập sai PIN 1 lần | Trong ~1 giây có ảnh "Sai PIN" trong mục Ảnh sự kiện |
| 16 | Rút nguồn ESP32-CAM | Sau ~5 giây chấm camera đỏ "Mất kết nối", khóa vẫn mở được bằng PIN |
| 13 | `curl` gửi `POST /face` với chữ ký bịa, hoặc gửi lại gói cũ | Bị từ chối, cửa không mở |

Bản đầy đủ 37 kịch bản kiểm thử nằm trong file hướng dẫn HTML và báo cáo.

## 🧯 Xử lý lỗi thường gặp

| Hiện tượng | Cách sửa |
|---|---|
| Máy tính không nhận cổng COM / ttyUSB | Dùng cáp USB có truyền dữ liệu, cài driver CP210x/CH340 |
| LED không sáng | Kiểm tra chiều LED (chân dài nối phía điện trở), kiểm tra LED và điện trở có nằm đúng hàng breadboard, nạp lại code |
| Relay hoạt động ngược | `RELAY_ACTIVE_LOW = false` |
| Relay không nhả | Rút jumper JD-VCC, nối JD-VCC với 5V và VCC với 3V3 |
| Báo động liên tục (PIR) | Chưa lắp PIR thì đặt `USE_PIR = false`; đã lắp thì vặn Sx giảm tầm xa, Tx hết ngược chiều kim đồng hồ |
| Vẫy tay mà PIR không phản ứng | Chờ hết 30 giây đầu; vẫy cách nhau vài giây để OUT kịp về LOW |
| Bị tạm khóa tới 8 phút | Đã sai nhiều đợt liên tiếp. Chờ hết thời gian; nhập đúng PIN một lần là về lại 30 giây |
| Quên PIN | Flash chỉ có mã băm. Bật *Tools → Erase All Flash Before Sketch Upload* rồi nạp lại, PIN về `1234` |
| Bấm nút không có tác dụng | Dùng 2 chân **chéo nhau** của nút |
| Web hiện "MẤT KẾT NỐI" | Tắt 4G, kết nối lại WiFi `SmartLock-ESP32`, kiểm tra nguồn ESP32 |
| Không thêm được khuôn mặt (trang `/enroll` đòi đăng nhập) | Đăng nhập tài khoản admin mặc định `admin` / `SmartLock@08`; đổi bằng `python face_ai.py set-admin` |
| Web "Camera AI: mất kết nối" | Laptop vào WiFi `SmartLock-ESP32` và chạy `python face_ai.py run` |
| Khóa báo "Chữ ký sai" dù đúng người | `lock_secret` trong `config.json` phải giống hệt `FACE_SECRET` trong code khóa |
| Nhận nhầm / không nhận ra | Đủ sáng (bật flash `/flash?on=1`), đăng ký lại 15 ảnh tại đúng chỗ đứng, chỉnh `threshold` |
| ESP32-CAM khởi động lại liên tục | Nguồn yếu: dùng sạc 5V/2A riêng, dây ngắn, không lấy chung USB với khóa |
| Khung camera "Chưa thấy ESP32-CAM" | Camera chưa vào WiFi: kiểm tra nguồn 5V, Serial của camera phải in `Camera: http://192.168.4.50`; điện thoại phải đang ở WiFi `SmartLock-ESP32` |
| Có hình trực tiếp nhưng không có ảnh sự kiện | Board không có PSRAM hoặc chưa chọn *PSRAM: Enabled* khi nạp; `CAM_KEY` ở hai file `.ino` phải giống nhau |

## 🚧 Hạn chế & hướng phát triển

**Hạn chế còn lại**
- Dùng HTTP nên PIN gửi đi không được mã hóa trong WiFi của khóa.
- Mật khẩu WiFi `12345678` nằm trong code, chưa đổi được trên web.
- PIN chỉ 4–8 chữ số: ai đọc được flash vẫn có thể thử hết tổ hợp trên máy tính, mã băm chỉ làm chậm và không lộ PIN trực tiếp.
- Bộ đếm sai dùng chung: kẻ gian cố tình nhập sai có thể làm chủ nhà phải chờ tạm khóa (chủ nhà vẫn vào bằng nút EXIT bên trong).
- Relay chỉ mô phỏng chốt khóa; breadboard dễ lỏng chân khi di chuyển.
- **AI chưa chống ảnh giả**: giơ ảnh in/ảnh điện thoại của thành viên có thể bị nhận là người thật. Cửa quan trọng nên bật `FACE_2FA = true`.
- Máy chủ AI cần laptop bật trong WiFi của khóa; tắt laptop thì chỉ còn mở bằng PIN và nút EXIT.

**Hướng phát triển**
- Chống ảnh giả: yêu cầu chớp mắt/quay đầu, hoặc camera hồng ngoại/độ sâu.
- Chạy AI ngay trên ESP32-S3 (có tăng tốc AI) bằng ESP-IDF + esp-who để không cần laptop.
- HTTPS với chứng chỉ tự ký, hoặc MQTT qua TLS.
- Đổi mật khẩu WiFi trên web và lưu vào flash.
- Chế độ STA để ESP32 vào WiFi nhà. Gửi thông báo Telegram khi có báo động. Mã OTP cho khách.
- Nối relay CH1 với khóa chốt điện 12V (dùng nguồn riêng, mắc thêm diode 1N4007); gắn còi/đèn chớp 5V vào relay CH2.
- Hàn lên board đục lỗ hoặc làm PCB để mạch chắc chắn hơn.
