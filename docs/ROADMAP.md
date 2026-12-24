# Lộ trình TriBot AI

Cập nhật 24/12/2026. "Xong" nghĩa là có mã và có kiểm thử; cột ghi chú nói rõ đã thử đến đâu.

| Phần | Tình trạng | Ghi chú |
|---|---|---|
| Khảo sát 45 repository nhạc và trợ lý | Xong | `docs/research/`. Chưa có OpenVoiceOS, Home Assistant, Wyoming và sản phẩm thương mại |
| TriMusic: tìm, phát, đổi nguồn, sở thích | Xong | Đã thử trên board. Nhạc Việt phổ biến bị chặn bởi nguồn |
| TriMusic: tìm theo lời, bandit, tự tạo playlist | Chưa làm | |
| TriMind: ghi nhớ, độ tin cậy, hết hạn, nhiều người | Xong phần lõi | Nhiều người phân biệt theo tên được nhắc, không nhận ra giọng |
| TriCare: an toàn, thở, grounding, nhật ký, phong cách | Xong phần lõi | `docs/tricare/SAFETY.md` |
| TriCare: khảo sát 30 nghiên cứu và bộ dữ liệu | Chưa làm | |
| TriCare: mô hình cảm xúc giọng nói | Chưa làm | Xem điểm chặn |
| TriVoice: AEC, ngắt lời khi robot đang nói | Một phần | Xem MAX 5 |
| TriSearch: tra cứu Internet | Chưa làm | Thời tiết đã có |
| TriAgent: nhắc việc, báo thức, Pomodoro | Xong | Chưa thử hết bằng giọng nói. Chưa có IoT |
| TriEmotion: mascot, 122 clip, nhép miệng, phổ nhạc, nhảy theo nhịp | Xong | 11 đến 18 khung hình/giây, mục tiêu là 20. Nhịp là ước lượng. Chưa nén theo khung chênh lệch. Pack hình nguyên khối không nhép miệng |
| Khảo sát 100 hình Hazen | Không làm | Pinterest chặn công cụ tự động, và chưa có quyền dùng hình. Đã dùng 22 hình chủ dự án cung cấp trong pack riêng |
| MAX 1: đo phần cứng | Xong | `docs/research/HARDWARE_BASELINE.md` |
| MAX 3: điều phối theo tài nguyên | Một phần | Tự giảm khung hình khi bận; chưa có định tuyến mô hình |
| MAX 4: các mô hình Tiny | Chưa làm | Xem điểm chặn. SRAM trống thấp nhất 33 KB |
| MAX 5: AEC, ngắt lời, equalizer | Một phần | AEC chạy khi chờ từ đánh thức. "Jarvis" nghe được 25/40 lần trong nhạc. Ngắt lời khi robot nói mới được 5/19. Chưa có equalizer |
| MAX 9: hoạt động ngoại tuyến | Một phần | Nhạc trong máy, nhắc việc, bài tập thở chạy tại chỗ, nhưng nhận dạng lời nói vẫn cần mạng |
| MAX 11: so sánh từng phần | Chưa làm | |
| Bộ câu lệnh | 1.175 câu + 100 câu cũ | Do người viết mã soạn, chưa có câu từ người dùng khác |
| Danh sách bài đánh số, chọn bằng lời hoặc nút BOOT | Xong | Nghe câu ngắn còn kém khi nói nhỏ hoặc xa |
| Cài từ trình duyệt | Đã có trang và bước CI, chưa mở | Cần repo công khai và bật GitHub Pages. Chưa thử nạp qua trang này |
| Chạy liên tục 72 giờ, đo pin | Chưa làm | CPU đã đo ở `HARDWARE_BASELINE.md` |
| Chuẩn bị GitHub | Xong, repo còn riêng tư | README hai thứ tiếng, sơ đồ, giấy phép, CI. Có ảnh và video robot thật |

## Điểm chặn

- **Nhạc Việt phổ biến:** chưa tìm được nguồn vừa miễn phí vừa được phép phát trọn bài gốc.
- **Ra lệnh khi nhạc đang phát:** phải gọi "Jarvis" trước. AEC bằng phần mềm lấy tham chiếu từ bộ đệm loa; ở âm lượng 90 vẫn phải gọi to, gần.
- **Mô hình cảm xúc giọng nói:** chưa có bộ dữ liệu tiếng Việt đã kiểm tra giấy phép; huấn luyện trên Kaggle hoặc Colab cần chủ dự án đăng nhập. Mô hình học từ giọng diễn tiếng Anh nhiều khả năng không đúng với tiếng Việt.
- **MusicBrainz** trả lỗi 503 khoảng 5/6 lần khi thử ngày 24/12/2026. Đã dùng Wikidata trước, MusicBrainz là dự phòng.

## Kết quả hiểu lệnh nhạc trên bộ câu mới

| Bộ | Số câu | Lần chấm đầu | Sau khi sửa luật |
|---|---|---|---|
| `test.tsv` | 392 | 43,6% | 77,8% |
| `test2.tsv` | 158 | 55,1% | 69,0% |

Lần chấm đầu là con số nên tin. Chi tiết từng câu sai: `docs/research/test_first_score.txt` và `test2_first_score.txt`. Trong ba bộ câu, robot tự hành động 110 lần mà không hỏi máy chủ, không lần nào sai; hai bộ kiểm tra đã được dùng để sửa luật nên con số này lạc quan.
