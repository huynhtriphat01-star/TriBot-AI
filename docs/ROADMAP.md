# Lộ trình

Cập nhật 25/12/2026. "Xong" nghĩa là có mã và đã thử; cột ghi chú nói rõ thử đến đâu.

## Đã có

| Phần | Ghi chú |
|---|---|
| Tìm và phát nhạc, đổi nguồn, học sở thích | Đã thử trên board. Nhạc Việt phổ biến bị giới hạn bởi nguồn |
| Danh sách bài đánh số, chọn bằng lời hoặc nút BOOT | Câu ngắn còn nghe kém khi nói nhỏ hoặc xa |
| Ghi nhớ có độ tin cậy và ngày hết hạn | Phân biệt nhiều người theo tên được nhắc, không nhận ra giọng |
| Nhắc việc, báo thức, phiên tập trung, thời tiết | Chưa thử hết bằng giọng nói |
| Bài tập thở, grounding, nhật ký tâm trạng | Xem [an toàn](tricare/SAFETY.md) |
| Mascot 122 hoạt ảnh, nhép miệng, nhảy theo nhịp | 11 đến 18 khung hình/giây, mục tiêu là 20. Nhịp là ước lượng |
| Lọc tiếng loa khi chờ từ đánh thức | "Jarvis" nghe được 25/40 lần trong nhạc |

## Làm tiếp

| Việc | Vì sao |
|---|---|
| Chọn từ đánh thức hợp giọng người Việt | Giọng thật của chủ robot được nhận kém hơn giọng máy nhiều |
| Ngắt lời khi robot đang nói | Mới được 5/19 lần gọi |
| Bản phát hành cài sẵn và trang cài từ trình duyệt | Hiện phải tự build. Trang đã có, chưa mở và chưa thử nạp thật qua trang |
| Bộ câu lệnh do người dùng khác nói | 1.275 câu hiện nay do người viết mã soạn |
| Chạy liên tục 72 giờ, đo điện năng | Chưa làm |
| Tìm bài theo lời hát, tự tạo danh sách phát | Chưa làm |
| Tra cứu Internet, điều khiển thiết bị trong nhà | Chưa làm |

## Đang bị chặn

- **Nhạc Việt phổ biến:** chưa tìm được nguồn vừa miễn phí vừa được phép phát trọn bài gốc.
- **Nhận cảm xúc qua giọng nói:** chưa có bộ dữ liệu tiếng Việt đã kiểm tra giấy phép. Mô hình học từ giọng diễn tiếng Anh nhiều khả năng không đúng với tiếng Việt. SRAM trống thấp nhất chỉ 33 KB.
- **Nhận dạng lời nói khi mất mạng:** cần mô hình lớn hơn chip này chạy được. Nhạc trong máy, nhắc việc và bài tập thở vẫn chạy tại chỗ.
- **Tra ca sĩ qua MusicBrainz:** máy chủ trả lỗi 503 khoảng 5/6 lần khi thử ngày 24/12/2026, nên Wikidata được hỏi trước.

Kết quả hiểu lệnh nhạc nằm trong [phần kỹ thuật](research/TECHNICAL_GAPS.md).
