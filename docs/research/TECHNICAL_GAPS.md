# Khoảng trống kỹ thuật và phần TriBot đã làm

Cập nhật 24/12/2026. Bằng chứng về dự án khác nằm trong `COMPETITOR_AUDIT.md`.

## Giới hạn lớn nhất: nguồn nhạc

Không tìm được nguồn **trực tuyến** nào vừa miễn phí, vừa được phép, vừa có trọn bài gốc của ca sĩ Việt phổ biến (Jack, Sơn Tùng M-TP, HIEUTHUHAI, Mỹ Tâm). Thuật toán tìm kiếm tốt hơn không giải quyết được việc này. TriBot báo thật khi không có nguồn phát.

| Câu nói | Hiện nay |
|---|---|
| Bài hoặc ca sĩ mà chủ máy đã tự nạp vào robot (khoảng 25 bài) | Phát trọn bài, không cần mạng để tải nhạc |
| Bài Việt phổ biến chưa nạp | Báo không có nguồn được phép, đề nghị radio |
| Mở nhạc Việt, nhạc trẻ, radio | VOV3 trực tiếp |
| Mở nhạc để học, ngủ, tập gym, thư giãn | Trọn bài, giấy phép Creative Commons |
| Mở nhạc thịnh hành | Bảng xếp hạng quốc tế trên Audius, không phải bảng xếp hạng Việt Nam |
| Bài hoặc nghệ sĩ có tài khoản xác minh trên Audius | Trọn bài |

## Đã làm

| Khoảng trống | Cách làm | Tệp |
|---|---|---|
| Hiểu lệnh tiếng Việt không cần máy chủ | Luật trên chữ đã bỏ dấu, giữ lại chữ gốc | `main/music/music_intent.cc` |
| Tên gọi khác của ca sĩ | Bảng tên gọi, gồm cả cách nhận dạng giọng nói viết sai | `main/music/music_match.cc` |
| Phát nhầm bài trùng tên | Đối chiếu ca sĩ với MusicBrainz, không chắc thì hỏi | `main/music/music_player.cc` |
| Học sở thích trên chip | Trung bình trượt mức độ nghe, khen/chê, điểm theo ca sĩ, tối đa 24 bài trong NVS | `main/music/music_taste.cc` |
| Tìm nhạc làm đứng robot | Tìm trên luồng riêng, luồng chính chờ tối đa 6 giây | `main/music/music_player.cc` |
| Nhạc làm nghẽn mạng | 64 bộ đệm Wi-Fi trong PSRAM thay vì 6 | `main/boards/tribot-ai/sdkconfig.tribot` |

## Kết quả hiểu lệnh

Chạy trên máy tính, chấm trên chữ. **Không đo lỗi nhận dạng giọng nói.** Câu lệnh do người viết mã tự soạn.

- A: mẫu câu cố định. B: bộ so tên bài trước đây của TriBot. C: bộ mới.

| Bộ câu | Số câu | A | B | C |
|---|---|---|---|---|
| `commands.tsv`, đã dùng để chỉnh luật | 625 | 14,4% | 53,3% | 98,2% |
| `heldout.tsv`, lần chấm đầu | 50 | 14% | 28% | **36%** |
| `heldout.tsv`, sau khi chỉnh luật theo bộ này | 50 | 14% | 28% | 100% |
| `heldout2.tsv`, chấm một lần, không chỉnh theo | 50 | 10% | 30% | **56%** |

Hai bộ lớn hơn, viết sau:

| Bộ câu | Số câu | Lần chấm đầu | Sau khi sửa luật |
|---|---|---|---|
| `test.tsv` | 392 | 43,6% | 77,8% |
| `test2.tsv` | 158 | 55,1% | 69,0% |

Trong cả năm bộ, robot tự hành động 127 lần mà không hỏi máy chủ, không lần nào sai. Phần lớn các bộ đã được dùng để sửa luật nên con số này lạc quan.

Từng câu sai của hai bộ này nằm trong `test_first_score.txt` và `test2_first_score.txt`. Con số nên tin là các lần chấm đầu, từ 36% đến 56%. Vì vậy robot chỉ tự làm khi luật nhận ra rõ và không cần tìm trên mạng; các câu còn lại do mô hình ngôn ngữ trên máy chủ hiểu. Chưa đo phần máy chủ.

Sau lần chấm cuối có sửa một luật để câu "Tôi hay nghe nhạc lúc lái xe" không còn bị hiểu là yêu cầu mở nhạc.

Bản hiện tại đạt 96% trên `heldout.tsv` và 62% trên `heldout2.tsv`, vì luật còn thay đổi sau hai lần chấm trên. `sh scripts/tests/run_tribot_tests.sh` chấm lại cả năm bộ câu và báo lỗi nếu điểm tụt.

## Đo trên board thật

Các câu lệnh được đưa thẳng vào chương trình dưới dạng chữ, không qua micro. "Phát được" nghĩa là log cho thấy âm thanh đã giải mã và đưa ra loa; chủ máy đã nghe thử radio và nhạc để học ngày 24/12/2026 và xác nhận tiếng rõ, liền mạch. Các dòng khác chưa có người nghe xác nhận.

| Yêu cầu | Kết quả |
|---|---|
| Mở nhạc Jack | Bắt đầu phát sau khoảng 0,1 giây |
| Mở radio | Có tiếng sau 2,1 giây (trước đó khoảng 4 giây) |
| Nhạc để học | Có tiếng sau khoảng 17 giây |
| Nhạc thịnh hành | Có tiếng sau 7,7 giây (trước đó 14 đến 17 giây) |
| Mở nhạc deadmau5 | Có tiếng sau 12,1 giây (trước đó chưa đo) |
| "Strobe", chỉ nói tên bài | Xác định là của deadmau5, có tiếng sau khoảng 17 giây |
| Hồng Nhan, Lạc Trôi (đo khi hai bài này chưa được nạp vào máy) | Không có nguồn được phép, không phát bài khác |
| Mở những bài tôi thích, sau khi khởi động lại | Phát đúng bài đã khen |

## Còn thiếu

- Thời gian chờ nhạc Audius còn 8 đến 12 giây, phần lớn do ba máy chủ nối tiếp nhau. Link trực tiếp nhanh hơn nhưng 2 trong 10 máy chủ không trả lời khi thử.
- MusicBrainz hay trả lỗi 503. Khi đó robot báo không có nguồn thay vì đoán.
- Chưa có bandit theo ngữ cảnh, độ tương đồng cosine và danh sách phát tự sinh; gác lại theo yêu cầu ưu tiên phát nhạc trước.
- Chủ máy xem và xóa được lịch sử, nhưng chưa sửa được từng mục. Xuất lịch sử cần một công cụ gọi MCP dành cho chủ máy.
