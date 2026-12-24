# TriBot AI

Trợ lý giọng nói tiếng Việt trên ESP32-S3 N16R8, dựa trên XiaoZhi ESP32 v2.6.0 (MIT).

| Linh kiện | Chân |
|---|---|
| INMP441 | WS=4, SCK=5, SD=6, L/R=GND, VDD=3V3 |
| MAX98357A | DIN=7, BCLK=15, LRC=16, VIN=5V |
| ST7735 160x128 | RST=8, DC=9, CS=10, MOSI=11, SCK=12, đèn nền nối 3V3 |

## Tính năng riêng

- Mở nhạc bằng câu nói tự nhiên: tên bài, tên ca sĩ (kể cả tên gọi khác như J97), bài tôi thích, bài lúc nãy, bài hôm
  qua, radio nhạc Việt, nhạc để học, ngủ, tập gym. Câu nào chắc chắn thì robot tự làm ngay, không chờ máy chủ.
- Học sở thích ngay trên máy từ việc nghe hết, bỏ qua, khen hoặc chê (`main/music/music_taste.h`). Lịch sử giữ lại khi
  mất điện và không tự gửi đi đâu. Nói "xóa lịch sử nghe nhạc" để xóa.
- Nhắc việc, báo thức một lần hoặc hằng ngày; đến giờ thì reo rồi nói (`companion.cc`, `reminders.cc`).
- Phiên học Pomodoro, đếm giờ trên màn hình.
- Thời tiết từ Open-Meteo, nhớ thành phố hay dùng (`weather.cc`).
- Tâm trạng và mức độ thân thiết lớn dần theo thời gian (`bond.cc`).
- Ghi nhớ điều người dùng kể, có độ chắc chắn và ngày hết hạn (`user_memory.cc`). Xem, sửa, xóa bằng lời nói.
- Mascot hoạt hình phản ứng theo hội thoại và nhạc, đổi được bằng pack riêng (`mascots/README.md`). Khi người dùng nói
  chuyện buồn, robot chỉ dùng hoạt ảnh nhẹ nhàng trong 10 phút.
- TriCare: bài tập thở, grounding, nhật ký tâm trạng (tắt mặc định), lời khuyên có nguồn, số điện thoại hỗ trợ. Đọc
  `docs/tricare/SAFETY.md` trước khi sửa phần này.
- Khuôn mặt động (`tribot_display.cc`). Tính cách nằm trong `persona.txt`, dán vào phần giới thiệu vai trò ở xiaozhi.me.

Kiểm thử không cần board: `sh scripts/tests/run_tribot_tests.sh`.

## Build và nạp

Chạy ở thư mục gốc. Đặt biến `IDF_PATH`, hoặc ghi `set IDF_PATH=...` vào `idf.local.cmd` (git bỏ qua tệp này):

    idf.cmd build
    idf.cmd -p COM5 flash monitor

Cấu hình riêng của TriBot nằm trong `sdkconfig.tribot`. Chép thay đổi sang `config.json` cho `scripts/build.py`; riêng ngôn ngữ và từ đánh thức thì truyền bằng `--language` và `--wake-word`. Sau khi sửa file này, xóa `sdkconfig` rồi build lại.

## Chỉnh màn hình và wake word

- Sai màu, lệch hoặc ngược hình: sửa các hằng `DISPLAY_*` trong `config.h`.
- Micro: `AUDIO_INPUT_HIGH_PASS_HZ` (lọc ù) và `AUDIO_INPUT_GAIN` (độ to) trong `config.h`.
- Wake word: "Jarvis", chọn bằng `CONFIG_SR_WN_WN9_JARVIS_TTS`. Đổi sang từ có sẵn khác thì thay dòng này bằng một mục
  `CONFIG_SR_WN_WN9_*` khác của ESP-SR. Sau khi đổi phải nạp lại cả phân vùng `assets`, vì mô hình nằm ở đó.

## Âm nhạc

Thêm nguồn nhạc bằng cách viết một lớp con của `MusicProvider` (`main/music/music_provider.h`) và gọi
`AddProvider()` trong `tribot_board.cc`. Khi được yêu cầu một bài hoặc ca sĩ, robot tìm theo thứ tự: kho nhạc trong máy
(`local_provider.h`), Audius, danh mục MP3 riêng trên mạng (`catalog_provider.h`). Nếu chỉ biết tên bài và người đăng
chưa được xác minh, robot đối chiếu ca sĩ với Wikidata rồi MusicBrainz (`song_identifier.h`). Có nhiều ca sĩ cùng tên bài thì chọn theo
sở thích hoặc hỏi lại. Không nguồn nào được phép phát thì robot nói thật, không mở bài khác.

Nhạc theo hoàn cảnh lấy từ Openverse, giới hạn 10 lượt tìm mỗi ngày (`openverse_provider.h`). Radio là kênh VOV3.
Vì sao chọn các nguồn này: `docs/research/LICENSE_AUDIT.md`.

Kho nhạc trong máy là phân vùng `songs` (khoảng 11 MB, tức hơn 100 phút Opus 16 kbps). Đổi lại, chỉ có một ngăn firmware nên phải cập nhật qua USB. Nén các bài bạn có quyền dùng
vào thư mục `songs/`, đặt tên `Tên bài - Ca sĩ.opus` (nhận cả `.mp3`), rồi đóng gói và nạp:

    ffmpeg -i bai.mp3 -vn -map_metadata -1 -ac 1 -c:a libopus -b:a 16k -frame_duration 60 "songs/Tên bài - Ca sĩ.opus"
    python scripts/pack_songs.py songs songs.bin
    python -m esptool --port COM5 --after watchdog-reset write-flash 0x4e0000 songs.bin

Khi bạn nói "tôi muốn nghe nhạc" hoặc "có những bài gì", màn hình hiện danh sách đánh số từ kho này (`music_menu.h`):
ca sĩ, trộn tất cả, rồi từng bài. Trả lời bằng số, tên, "mix 1 với 2", "trang sau" hoặc "thôi". Danh sách tự tắt sau
60 giây. Nút BOOT cũng chọn được: bấm để xuống dòng, giữ 0,7 giây để mở bài. "Mix Jack với Sơn Tùng" dùng được bất cứ lúc nào.

Sở thích, ghi nhớ và nhật ký nằm ở phân vùng `user`. Khi nâng cấp từ bản có cách chia bộ nhớ khác, phải nạp cả bảng phân vùng
(`build/partition_table/partition-table.bin` tại 0x8000) và assets (`build/generated_assets.bin` tại 0x3e0000), rồi nạp lại kho nhạc.
