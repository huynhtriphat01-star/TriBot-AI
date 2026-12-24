# TriBot AI

**Người bạn đồng hành nói tiếng Việt trên một con ESP32-S3: trò chuyện, mở nhạc, ghi nhớ và có khuôn mặt.**

[English](README.md) | Tiếng Việt

TriBot chạy trên một board ESP32-S3 với micro, mạch khuếch đại nhỏ và màn hình 1.8 inch. Không cần máy tính, điện thoại hay API trả phí chạy kèm. Dự án xây trên [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) v2.6.0, nền tảng lo phần âm thanh và kết nối máy chủ trợ lý. [Phần nào kế thừa, phần nào mới](docs/tribot/ARCHITECTURE.md#inherited-and-new) được liệt kê theo từng tệp.

![Mascot nguyên bản, vẽ bằng chính engine chạy trên chip](docs/images/mascot.gif)

*Khung hình do engine mascot của firmware vẽ, chạy trên máy tính.*

## Làm được gì

- **Gọi "Jarvis" để đánh thức**, nhận ngay trên chip, cả khi đang phát nhạc. Tiếng loa được lọc khỏi micro nhờ đọc lại bộ đệm DMA của I2S, không cần thêm linh kiện.
- **Mở nhạc bằng câu nói**: tên bài, ca sĩ, "bài tôi thích", "bài hôm qua", nhạc để học. Các nguồn nhạc dùng chung giao diện `MusicProvider`. Không nguồn nào được phép phát thì robot nói thật, không mở bài khác.
- **Học sở thích ngay trên máy** từ việc bạn nghe hết, bỏ qua, khen hay chê.
- **Ghi nhớ điều bạn kể**, có độ chắc chắn và ngày hết hạn. Xem, sửa, xóa bằng lời nói.
- **Mascot hoạt hình**: 122 hoạt ảnh ghép từ nhiều lớp và đường chuyển động, nhép miệng, nhảy theo nhịp ước lượng. Đổi nhân vật bằng gói hình riêng.
- **Giúp việc hằng ngày**: nhắc việc, báo thức, phiên tập trung, thời tiết, bài tập thở và grounding.

## Phần cứng

| Linh kiện | Chân |
|---|---|
| ESP32-S3 **N16R8** (flash 16 MB, PSRAM octal 8 MB) | |
| Micro INMP441 | WS 4, SCK 5, SD 6, L/R nối GND |
| Mạch khuếch đại MAX98357A và loa | DIN 7, BCLK 15, LRC 16 |
| Màn hình ST7735 160x128 | RST 8, DC 9, CS 10, MOSI 11, SCK 12 |

![Sơ đồ nối dây](docs/images/wiring.svg)

## Build và nạp

Cần [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32s3/get-started/) 6.0.1 trở lên (dự án phát triển trên 6.1.1). **Nạp firmware sẽ ghi đè board**, hãy sao lưu trước nếu còn cần dữ liệu cũ.

```bat
rem Windows: đặt IDF_PATH trước, hoặc ghi vào idf.local.cmd
idf.cmd build
idf.cmd -p COM5 flash monitor
```

```sh
# Linux, macOS: trong cửa sổ lệnh đã bật ESP-IDF
python3 scripts/build.py tribot-ai --name tribot-ai --language vi-VN --wake-word wn9_jarvis_tts
idf.py -p /dev/ttyACM0 flash monitor
```

Sau đó:

1. Dùng điện thoại vào Wi-Fi `TriBot-XXXX` rồi chọn mạng nhà bạn.
2. Robot đọc một mã số. Thêm thiết bị bằng mã đó tại [xiaozhi.me](https://xiaozhi.me).
3. Dán [`persona.txt`](main/boards/tribot-ai/persona.txt) vào phần giới thiệu vai trò và chọn tiếng Việt.
4. Gọi "Jarvis".

Thêm nhạc, hình và đổi từ đánh thức: xem [hướng dẫn board](main/boards/tribot-ai/README.md) và [hướng dẫn mascot](mascots/README.md).

## Kết quả đo

Đo trên board ngày 24/12/2026. Giọng thử là giọng máy đọc trộn vào tín hiệu micro, nên kết quả với người thật trong phòng sẽ khác. Cách đo và toàn bộ số liệu: [baseline phần cứng](docs/research/HARDWARE_BASELINE.md).

| Phép thử | Kết quả |
|---|---|
| Gọi khi yên tĩnh | 8/8 |
| Gọi khi đang phát nhạc, âm lượng 60 và 90 | 25/40; cụm từ tự đặt ban đầu được 11/40 |
| Đánh thức nhầm | không có trong 60 giây nhạc |
| Ngắt lời khi robot đang nói | 5/19 lần gọi, **chưa ổn định** |
| Hiểu lệnh nhạc trên câu chưa từng thấy | 43,6% và 55,1%, trước khi dùng các câu sai để sửa luật |
| Mascot | 11 đến 18 khung hình/giây, khoảng 10 khi phát nhạc; chưa đạt mục tiêu 20 |
| Bộ xử lý khi phát nhạc | 68% và 45% của hai nhân |

## Giới hạn

- Trò chuyện cần Internet. Sau từ đánh thức, **giọng nói của bạn được gửi lên máy chủ xiaozhi.me**. Điều khiển nhạc, nhắc việc và bài tập chạy trên chip nhưng vẫn cần máy chủ đó nhận dạng lời nói.
- Nhiều bài nhạc Việt phổ biến chưa có nguồn miễn phí nào cho phép phát trọn bài. Bạn có thể lưu các tệp MP3 mà mình có quyền dùng.
- TriBot **không phải thiết bị y tế hay tâm lý**, không chẩn đoán hay điều trị, và bộ nhận câu nguy hiểm trên chip còn bỏ sót nhiều. Hãy đọc [an toàn và quyền riêng tư](docs/tricare/SAFETY.md).
- Điều robot ghi nhớ nằm trên chip và chưa được mã hóa.
- Chưa thử chạy liên tục nhiều ngày.

## Kiểm thử

```sh
sh scripts/tests/run_tribot_tests.sh   # không cần board; dùng g++ hoặc đặt CXX; Python cần Pillow
```

GitHub Actions chạy cùng bộ kiểm thử này và build firmware.

## Tài liệu

- [Kiến trúc](docs/tribot/ARCHITECTURE.md) (tiếng Anh)
- [Lộ trình](docs/ROADMAP.md), [các thay đổi](CHANGELOG.md), [đóng góp](CONTRIBUTING.md)
- [Phần mềm, dịch vụ và tài nguyên bên thứ ba](docs/tribot/THIRD_PARTY.md)
- [So sánh với 45 dự án liên quan](docs/research/COMPETITOR_AUDIT.md)
- [README gốc của XiaoZhi](README_xiaozhi.md)

## Giấy phép

[MIT](LICENSE), giống XiaoZhi ESP32 và giữ nguyên thông báo bản quyền gốc. Một số thành phần có điều khoản riêng, ví dụ ESP-SR chỉ được dùng trên chip Espressif. Xem [danh sách bên thứ ba](docs/tribot/THIRD_PARTY.md).
