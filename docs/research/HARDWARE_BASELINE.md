# Baseline phần cứng

Đo ngày 24/12/2026 trên board TriBot (ESP32-S3, 240 MHz hai nhân, flash 16 MB, PSRAM octal 8 MB ở 80 MHz, cache dữ liệu 32 KB) bằng công cụ `self.system.get_resources`. Mỗi số là một lần đo trong khoảng 5 đến 20 giây, chưa lặp lại nên chưa có sai số.

## Vẽ mặt robot chỉ khi hình thay đổi

Trước đây mặt được vẽ lại 20 lần mỗi giây kể cả khi đứng yên.

| Trạng thái | Nhân 0 trước | Nhân 0 sau | Nhân 1 trước | Nhân 1 sau | Màn hình trước | Màn hình sau |
|---|---|---|---|---|---|---|
| Rảnh, chờ gọi | 5.5% | 3.7% | 70.5% | 39.4% | 36.2% | 7.9% |
| Đang phát radio | 26.8% | 24.4% | 71.9% | 61% | 27.5% | 20% |

Phần trăm tính trên một nhân.

## Bộ nhớ sau khi sửa

| Trạng thái | SRAM trống | Khối SRAM lớn nhất | SRAM trống thấp nhất từ lúc bật | PSRAM trống |
|---|---|---|---|---|
| Rảnh | 100.231 | 63.488 | 33.468 | 1.393.568 |
| Radio | 86.695 | 49.152 | 33.468 | 830.252 |
| MP3 trực tuyến | 71.231 | 32.768 | 33.468 | 836.188 |

Stack còn dư ít nhất: `Tmr Svc` 1.416, `ssl_receive` 1.740, `tcpip` 1.848, `audio_afe` 1.892 byte.

Các số trên đo trước khi có mascot. Phần dưới là sau khi có.

## Mascot

Pack 22 hình nguyên khối cao tới 108 điểm, màn hình SPI 20 MHz, vùng vẽ 160x128.

| Trạng thái | Khung hình/giây | Vẽ trung bình | Vùng thay đổi | Tác vụ vẽ | Tác vụ màn hình |
|---|---|---|---|---|---|
| Đứng yên | 11.5 | 12.2 ms | 57% | 8.8% | 19.3% |
| Phát nhạc trong máy | 15.7 | 11.8 ms | 56% | 9% | 39.3% |
| Trò chuyện | 17.5 | 5.9 ms | 28% | 9.8% | 31.9% |

Mục tiêu 20 đến 30 khung hình/giây **chưa đạt**: thực tế 11 đến 18 (khi đứng yên robot chủ động giảm xuống tối đa 15). Gửi trọn màn hình qua SPI 20 MHz đã mất khoảng 16 ms, và thư viện màn hình nhiều khả năng đợi bận trong lúc gửi. Tăng xung SPI có thể giúp nhưng vượt thông số của ST7735, cần nhìn tận mắt để kiểm tra nên chưa làm. Thời gian vẽ tính cả lúc bị tác vụ âm thanh chen ngang.

Các đợt đo có nhạc không ghi nhận lần cạn bộ đệm nào.

## Nhận xét

- Tác vụ nặng nhất là `audio_afe` (từ đánh thức và lọc tiếng), 31 đến 39% nhân 1. Khi rảnh, nhân 0 gần như trống.
- Đỉnh dùng SRAM xảy ra lúc khởi động, còn khoảng 33 KB. Đây là giới hạn cho mọi mô hình cần SRAM.
- Chưa đo: điện năng (không có thiết bị đo), chạy 72 giờ, tải khi đang trò chuyện.
