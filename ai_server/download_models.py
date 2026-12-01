"""Tải lại 2 mô hình của OpenCV Zoo vào thư mục models/ (khi thư mục bị xóa)."""
import os
import urllib.request

BASE = "https://github.com/opencv/opencv_zoo/raw/main/models/"
FILES = {
    "face_detection_yunet_2023mar.onnx": BASE + "face_detection_yunet/face_detection_yunet_2023mar.onnx",
    "face_recognition_sface_2021dec.onnx": BASE + "face_recognition_sface/face_recognition_sface_2021dec.onnx",
}
d = os.path.join(os.path.dirname(os.path.abspath(__file__)), "models")
os.makedirs(d, exist_ok=True)
for name, url in FILES.items():
    path = os.path.join(d, name)
    if os.path.exists(path) and os.path.getsize(path) > 100000:
        print("Đã có", name)
        continue
    print("Đang tải", name)
    urllib.request.urlretrieve(url, path)
print("Xong")
