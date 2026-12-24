# Giấy phép

Kiểm tra tệp giấy phép ở gốc kho và thông tin GitHub trả về, ngày 24/12/2026. Đây là ghi chú kỹ thuật, không phải tư vấn pháp lý.

## TriBot AI

Dựa trên 78/xiaozhi-esp32 (MIT). Phải giữ tệp LICENSE và ghi nguồn gốc khi công bố. Phần nhạc, bạn đồng hành và mặt robot được viết mới.

**Tệp nhạc trong `songs/` là bản chép riêng của chủ máy, không được đưa lên kho công khai.** Thư mục này đã nằm trong `.gitignore`.

## Nhóm được phép dùng lại mã, kèm ghi nguồn

78/xiaozhi-esp32 (MIT), xinnan-tech/xiaozhi-esp32-server (MIT), raullenchai/esp32-thinks (MIT), beancookie/xiaoclaw (MIT), vietanhdev/bap (MIT), han0519/desktop-robot-companion (MIT), Maggotxy/xiaozhi-esp32-music (MIT), wuooo339/xiaozhimusic (MIT), Luoqi2003/xiaozhi-esp32-music (MIT), joe12801/xiaozhi-esp32-music (MIT), xiaojie-yahu/xiaozhi-esp32-music-wechat (MIT), qaqbuyan/xiaozhi-esp32-qq-music (MIT), XuSenfeng/xiaozhi-esp32-server-music (MIT), kid941005/xiaozhi-esp32-s3-rlcd-4.2 (MIT), jianglixi-oss/xiaozhi-nas-tf-music (MIT), ABUGG-007/xiaozhi-mcp-music (MIT), epheterson/applemusic-mcp (MIT), CelliesProjects/eStreamPlayer32 (MIT), fidelity/mabwiser (Apache-2.0), david-cortes/contextualbandits (BSD-2-Clause), kahrendt/microWakeWord (Apache-2.0), mryndzionek/esp32s3_eye_kws_demo (MIT), jafarSalim/tinyml-keyword-spotting-esp32 (MIT)

## GPL: dùng lại mã thì cả firmware phải theo GPL

iamankushpandit/esp_ai (GPL-3.0), derdacavga/Esp32-Ai-Voice-Assistant (GPL-3.0), schreibfaul1/ESP32-audioI2S (GPL-3.0), VaAndCob/TuneBar (GPL-3.0)

## Giấy phép riêng, phải đọc trước khi dùng

espressif/esp-adf (NOASSERTION), espressif/esp-sr (NOASSERTION)

TriBot có dùng esp-sr để nhận từ đánh thức, đi kèm firmware Xiaozhi.

## Không có tệp giấy phép ở gốc: không được chép mã

ryannguyentran/xiaozhi-music-vn-fixed, ryannguyentran/mp3-proxy-musicVN-xiaozhi, maxjchuang/xiaozhi-music-mcp, bangjiong925-commits/xiaozhi-music-mcp, lixy123/xiaozhi_mcp_play_music, xiaoyaojingjv/xiaozhi-local-music-mcp, sle118/squeezelite-esp32, shirishjain/Music-Recommender-Engine, dkatz23238/music-recommendation-contextual-bandits, viksax/Music-Recommendation-using-Contextual-Bandit, MicheleAr00/music-discovery-CMAB, Sahilsbk/Adaptive-Music-Recommendation-System, Pager07/Context-aware-music-recommendation-system, FaiZaman/Context-Aware-Recommender-System, jackmorrison12/osti, jaaxk/spotify-pzn

## Nguồn nhạc và dữ liệu

| Nguồn | Phát trọn bài | Chi phí, khóa | Kết luận |
|---|---|---|---|
| [Audius](https://docs.audius.org) | Có, theo Open Music License | Không cần khóa | **Dùng.** Chỉ nhận tài khoản đã xác minh hoặc ca sĩ khớp MusicBrainz, vì có người đăng lại nhạc của người khác |
| VOV3, Đài Tiếng nói Việt Nam | Radio trực tiếp | Không cần khóa | **Dùng**, nghe trực tiếp luồng công khai của đài như một chiếc radio, không ghi lại. Chưa tìm được văn bản cho phép ứng dụng bên thứ ba, nên cần hỏi VOV trước khi phổ biến hoặc bán sản phẩm |
| [Openverse](https://api.openverse.org) (kho Jamendo) | Có, giấy phép Creative Commons | Không khóa, 10 lượt tìm/ngày | **Dùng** cho nhạc theo hoàn cảnh. Nhiều bài thuộc loại cấm thương mại (NC) |
| [MusicBrainz](https://musicbrainz.org) | Chỉ thông tin bài | Không cần khóa | **Dùng** để biết ai hát |
| [Deezer](https://developers.deezer.com/termsofuse) | Không | Phải được duyệt | **Loại.** Điều khoản 27/10/2026: âm thanh, kể cả đoạn nghe thử, chỉ được phát qua Deezer Widget |
| [Apple iTunes Search](https://performance-partners.apple.com/search-api) | Chỉ 30 giây | Không cần khóa | **Loại.** Đoạn nghe thử chỉ để quảng bá cửa hàng |
| [SoundCloud](https://developers.soundcloud.com/docs/api/register-app) | Tùy bài | Đăng ký cần gói trả phí Artist Pro | **Loại** vì phát sinh chi phí |
| Zing MP3, NhacCuaTui | - | Không tìm thấy API công khai | **Loại.** Các dự án khác dùng khóa lấy từ trang web |
| YouTube | - | - | **Loại.** Chính sách API cấm tách âm thanh |
| Internet Archive | Có | Không cần khóa | **Chưa dùng.** Giấy phép do người đăng tự khai, có cả tuyển tập nhạc trẻ đăng lại |
