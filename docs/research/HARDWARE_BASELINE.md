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

Từ khi có AEC, lúc phát nhạc mascot chạy tối đa 10 khung hình/giây (đo được 9,5) để nhường bộ xử lý.

## Lọc tiếng nhạc khỏi micro (AEC)

Tín hiệu tham chiếu đọc lại từ bộ đệm DMA của loa, căn theo thời điểm hoàn tất từng khối. AEC của ESP-SR, chế độ `FD_LOW_COST`.

Mức nhạc còn lại, thử 7 cấu hình trên cùng một đoạn thu ở âm lượng 90 (số dB lọc được ở giây cuối, càng cao càng tốt):

| Cấu hình | Khuếch đại micro 3 lần | 12 lần (cũ, bị cắt ngọn) | CPU một nhân |
|---|---|---|---|
| SR_LOW_COST, bộ lọc 4 | 20,9 | 9,7 | 29% |
| SR_LOW_COST, bộ lọc 2 | 11,4 | 7,6 | 11% |
| SR_HIGH_PERF, bộ lọc 4 | 20,9 | không đo | 27% |
| FD_LOW_COST, NLP thường | 48,2 | 17,2 | 45% |
| FD_LOW_COST, NLP mạnh nhất (đang dùng) | 46,4 | 20,7 | 45% |
| FD_HIGH_PERF, NLP mạnh nhất | 44,6 | không đo | 40% |
| VOIP_LOW_COST | 29,8 | không đo | 40% |

Lọc được nhiều dB không có nghĩa là nghe được nhiều hơn, vì NLP cũng cắt cả giọng người. Số lần nhận ra "Hi TriBot" khi nhạc đang phát trực tiếp,
5 giọng tổng hợp trộn vào tín hiệu micro, mỗi giọng 2 lần:

| Âm lượng | Mức giọng nói tại micro | Trước | Có AEC |
|---|---|---|---|
| 60 | -47 dBFS | 0/10 | 2/10 |
| 60 | -37 dBFS (to, gần) | 3/10 | 6/10 |
| 90 | -47 dBFS | 0/10 | 1/10 |
| 90 | -37 dBFS (to, gần) | 0/10 | 2/10 |

- 40 giây nhạc không có lần đánh thức nhầm nào; không mất khối micro nào.
- Số mẫu nhỏ, giọng là máy đọc và trộn số, chưa phải người thật trong phòng.
- Đã thử tự hạ nhạc khi nghe có tiếng người: hạ nhầm 6 lần trong 30 giây với nhạc có lời, nên đã bỏ.
- Nhân 0 dùng khoảng 90% khi phát nhạc (cả hoạt ảnh và AEC).
- Trò chuyện với kênh micro mới: máy chủ nhận đúng 2/2 câu mẫu.

### So từ đánh thức

"Hi TriBot" do MultiNet nhận dạng từ cách đọc; hai từ kia là mô hình WakeNet9 có sẵn của ESP-SR, huấn luyện riêng cho từng từ.
Cùng firmware AEC, cùng bài hát, âm lượng và mức giọng. Mỗi ô 10 lần gọi, 5 giọng tổng hợp đã được nghe rõ khi yên tĩnh.

| Âm lượng, giọng nói | Hi TriBot | Hi Lily | Jarvis |
|---|---|---|---|
| 60, -47 dBFS | 2 | 0 | 7 |
| 60, -37 dBFS | 6 | 9 | 10 |
| 90, -47 dBFS | 1 | 0 | 0 |
| 90, -37 dBFS | 2 | 8 | 8 |
| **Tổng / 40** | **11** | **17** | **25** |
| CPU nhân 0 khi phát nhạc | 88 đến 90% | 68% (hai mô hình cùng chạy) | như bên |
| PSRAM trống khi phát nhạc | 0,36 MB | 2,75 MB | như bên |

60 giây nhạc không có lần đánh thức nhầm nào với hai từ WakeNet. Giọng thử là giọng Anh do máy đọc, trộn số vào micro;
chưa thử giọng người Việt đọc "Jarvis", và chưa đo đánh thức nhầm lâu dài.

### "Jarvis" qua toàn bộ đường xử lý

Từ 24/12/2026 robot dùng "Jarvis". Giọng đọc tổng hợp trộn vào micro, robot tự nối máy chủ và trả lời như thật.

| Phép thử | Kết quả |
|---|---|
| Gọi khi yên tĩnh | 8/8 |
| Máy chủ nhận đúng câu hỏi mẫu và robot trả lời | 8/8 |
| Gọi khi robot đang nói, âm lượng 90 | 2/10 lần gọi |
| Gọi khi robot đang nói, âm lượng 60 | 3/9 lần gọi |
| Gọi khi đang phát nhạc, âm lượng 60 | được, 2 lượt thử |

## Câu trả lời ngắn và khử ồn

Micro thu tiếng ồn nền đều đều, sau khuếch đại to khoảng 1.250 rms, gần bằng giọng nói bình thường (chưa xác định được nguồn ồn). Vì vậy giọng gửi lên máy chủ được qua bộ khử ồn WebRTC của ESP-SR, mức nhẹ nhất, rồi bù độ to tối đa 3 lần.

Bốn câu "Tôi muốn nghe nhạc", "Trang sau", "Số hai", "Số mười hai", giọng máy đọc trộn vào tín hiệu micro, nói qua máy chủ thật. "Đúng" là robot làm đúng việc; "trăng sâu" được tính là "trang sau" vì robot hiểu cách nghe nhầm này.

| Mức giọng (rms) | Tắt khử ồn | Bật khử ồn |
|---|---|---|
| 2.000 | 1/4 | 3/4 |
| 2.600 | 3/4 | 2/2 (hai lượt không tính vì robot chưa kịp nghe) |
| **Tổng** | **4/8** | **5/6** |

- Ở mức 1.300, một đợt thử riêng có khử ồn đúng 0/5. Nói nhỏ hoặc xa vẫn không dùng được.
- Mẫu rất nhỏ, chưa có người thật. "Số hai" là câu khó nhất.
- Hai mức khử ồn mạnh hơn cho kết quả kém hơn trong đợt thử trước, nên không dùng.
- Từ đánh thức vẫn nghe tín hiệu chưa khử ồn.
- Khi trò chuyện: nhân 0 khoảng 41%, nhân 1 khoảng 58%; SRAM trống 77 KB.
- Hiện danh sách 25 bài mất 81 ms (trước đó 1.024 ms), chuyển trang 72 ms (trước đó 154 ms).

## Nhận xét

- Tác vụ nặng nhất là `audio_afe` (từ đánh thức và lọc tiếng), 31 đến 39% nhân 1. Khi rảnh, nhân 0 gần như trống.
- Đỉnh dùng SRAM xảy ra lúc khởi động, còn khoảng 33 KB. Đây là giới hạn cho mọi mô hình cần SRAM.
- Chưa đo: điện năng (không có thiết bị đo), chạy 72 giờ.
