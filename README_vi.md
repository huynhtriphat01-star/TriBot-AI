<p align="center"><img src="docs/images/banner.svg" alt="TriBot AI, người bạn đồng hành nói tiếng Việt trên một con ESP32-S3" width="100%"></p>

<p align="center">
  <a href="https://github.com/huynhtriphat01-star/TriBot-AI/actions/workflows/tribot.yml"><img alt="Build" src="https://github.com/huynhtriphat01-star/TriBot-AI/actions/workflows/tribot.yml/badge.svg"></a>
  <a href="https://github.com/huynhtriphat01-star/TriBot-AI/releases"><img alt="Bản phát hành" src="https://img.shields.io/github/v/release/huynhtriphat01-star/TriBot-AI?color=0891b2"></a>
  <a href="LICENSE"><img alt="Giấy phép MIT" src="https://img.shields.io/badge/license-MIT-22c55e"></a>
  <img alt="ESP32-S3 N16R8" src="https://img.shields.io/badge/chip-ESP32--S3%20N16R8-e7352c?logo=espressif&logoColor=white">
  <img alt="ESP-IDF 6.0.1+" src="https://img.shields.io/badge/ESP--IDF-6.0.1%2B-3b82f6">
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599c?logo=cplusplus&logoColor=white">
  <a href="https://github.com/78/xiaozhi-esp32"><img alt="XiaoZhi v2.6.0" src="https://img.shields.io/badge/based%20on-XiaoZhi%20v2.6.0-64748b"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Tiếng Việt</b></p>

<p align="center">
  <a href="#tính-năng">Tính năng</a> ·
  <a href="#nói-chuyện-với-robot">Nói chuyện</a> ·
  <a href="#phần-cứng">Phần cứng</a> ·
  <a href="#bắt-đầu-nhanh">Bắt đầu nhanh</a> ·
  <a href="#cách-hoạt-động">Cách hoạt động</a> ·
  <a href="#những-bài-toán-khó">Bài toán khó</a> ·
  <a href="#kết-quả-đo">Kết quả đo</a> ·
  <a href="#xử-lý-sự-cố">Xử lý sự cố</a>
</p>

TriBot là robot nhỏ biết trò chuyện bằng tiếng Việt, tìm và mở nhạc, nhớ điều bạn kể, và thể hiện cảm xúc trên màn hình 1.8 inch. Mọi thứ chạy trên một board ESP32-S3 với micro, mạch khuếch đại và màn hình. Không cần máy tính, điện thoại hay API trả phí chạy kèm.

Dự án xây trên firmware mã nguồn mở [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32), nền tảng lo phần âm thanh và kết nối máy chủ trợ lý. Hệ thống nhạc, lọc tiếng loa, engine mascot, trí nhớ và công cụ tự chăm sóc là [phần mới của dự án này](docs/tribot/ARCHITECTURE.md#inherited-and-new).

## Xem robot chạy

https://github.com/user-attachments/assets/60765189-e333-47f0-9248-6fd3cfb09317

Quay một mạch trên robot thật: robot hỏi thành phố, đọc thời tiết, rồi tìm nhạc để học bài. Riêng tiếng nhạc đã được tắt vì giấy phép của bài không cho dùng trong video.

## Tính năng

| | |
|---|---|
| 🎙️ **Lọc tiếng loa khi đang phát nhạc** | "Jarvis" được nhận ngay trên chip. Tiếng loa được lọc nhờ đọc lại bộ đệm DMA của I2S, không cần thêm linh kiện. |
| 🎵 **Mở nhạc theo yêu cầu** | Tên bài, ca sĩ, "những bài tôi thích" hay nhạc để học. Không nguồn nào được phép phát thì robot nói thật, không mở bài khác. |
| 💡 **Học sở thích ngay trên máy** | Từ bài bạn nghe hết, bỏ qua, khen hay chê. Lịch sử nằm lại trên robot. |
| 🧠 **Biết ghi nhớ** | Mỗi điều có độ chắc chắn và ngày hết hạn. Xem, sửa, xóa bằng lời nói. |
| 🍙 **Có khuôn mặt** | 122 hoạt ảnh ghép từ nhiều lớp và đường chuyển động, nhép miệng, nhảy theo nhịp ước lượng. Đổi nhân vật bằng gói hình. |
| ⏰ **Giúp việc hằng ngày** | Nhắc việc, báo thức, phiên tập trung và thời tiết. |
| 🌿 **Cùng bạn chậm lại** | Bài tập thở, grounding, và nhật ký tâm trạng tùy chọn, chỉ bật khi bạn đồng ý. |

![Sáu hoạt ảnh của mascot nguyên bản](docs/images/mascot.gif)

*Chào, vui, nhảy, nảy ra ý tưởng, yêu thích, ngủ. Hình do chính engine của firmware vẽ, chạy trên máy tính.*

## Nói chuyện với robot

Gọi **"Jarvis"**, đợi robot đáp rồi nói.

| Bạn nói | Robot làm |
|---|---|
| "Mở bài Sóng Gió của Jack" | Tìm đúng bài của đúng ca sĩ |
| "Mở những bài tôi thích" | Phát các bài bạn yêu thích |
| "Tôi muốn nghe nhạc" | Hiện danh sách đánh số trên màn hình; trả lời "số 6", tên bài, tên ca sĩ hoặc "trang sau". Hoặc bấm BOOT để xuống dòng, giữ BOOT để mở |
| "Mix Jack với Sơn Tùng" | Trộn xen kẽ bài của hai ca sĩ có trong máy |
| "Mở nhạc để học bài" | Phát nhạc nhẹ để học |
| "Mở nhạc Việt" | Mở đài VOV3 |
| "Chuyển bài", "To lên", "Dừng nhạc" | Sang bài khác, tăng âm lượng, dừng |
| "10 phút nữa nhắc tôi uống nước" | Đặt lời nhắc |
| "Hôm nay trời có mưa không?" | Đọc dự báo thời tiết |
| "Hãy nhớ là tôi thích cà phê sữa" | Ghi nhớ để dùng về sau |

Bảy dòng đầu được hiểu ngay trên chip sau khi máy chủ nhận ra câu nói. Các dòng còn lại do trợ lý xử lý. Khi nhạc đang phát, hãy gọi "Jarvis" trước mỗi lệnh.

## Phần cứng

![Mạch thật: ESP32-S3, màn hình, micro, mạch khuếch đại và loa](docs/images/photo.jpg)

| Linh kiện | Chân trên ESP32-S3 |
|---|---|
| Board ESP32-S3 **N16R8** | Bắt buộc có flash 16 MB và PSRAM octal 8 MB |
| Micro INMP441 | WS 4, SCK 5, SD 6, L/R nối GND |
| Mạch khuếch đại MAX98357A và loa 4 hoặc 8 ohm | DIN 7, BCLK 15, LRC 16 |
| Màn hình ST7735, 160x128 | RST 8, DC 9, CS 10, MOSI 11, SCK 12 |

![Sơ đồ nối dây](docs/images/wiring.svg)

## Bắt đầu nhanh

> [!WARNING]
> Nạp firmware sẽ ghi đè toàn bộ board. Hãy sao lưu trước nếu còn cần dữ liệu cũ.

**Cách dễ nhất:** mở **[trang cài](https://huynhtriphat01-star.github.io/TriBot-AI/)** bằng Chrome hoặc Edge trên máy tính, cắm board rồi bấm nút. Sau đó làm tiếp từ bước 3. Nếu muốn dùng esptool, lấy tệp `.bin` trong [bản phát hành](../../releases):

```sh
esptool --chip esp32s3 write-flash 0x0 tribot-ai-0.1.0.bin
```

Nạp bằng một tệp này sẽ xóa cả cài đặt Wi-Fi. Trang cài thì giữ lại, nếu bạn không chọn xóa thiết bị.

**Muốn sửa mã nguồn** thì tự build:

**1. Tải mã nguồn.** Cần [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32s3/get-started/) 6.0.1 trở lên. TriBot được phát triển trên bản 6.1.1.

```sh
git clone https://github.com/huynhtriphat01-star/TriBot-AI.git
cd TriBot-AI
```

**2. Build và nạp.**

<details open>
<summary><b>Windows</b></summary>

```bat
rem Thay bằng thư mục ESP-IDF và cổng COM của bạn
set IDF_PATH=C:\esp\esp-idf
idf.cmd build
idf.cmd -p COM5 flash monitor
```

</details>

<details>
<summary><b>Linux và macOS</b></summary>

Trong cửa sổ lệnh đã bật ESP-IDF:

```sh
python3 scripts/build.py tribot-ai --name tribot-ai --language vi-VN --wake-word wn9_jarvis_tts
idf.py -p /dev/ttyACM0 flash monitor
```

</details>

**3. Kết nối.**

1. Dùng điện thoại vào Wi-Fi `TriBot-XXXX` rồi chọn mạng nhà bạn (2.4 GHz).
2. Robot đọc một mã số. Thêm thiết bị bằng mã đó tại [xiaozhi.me](https://xiaozhi.me).
3. Tại đó, chọn tiếng Việt và dán [`persona.txt`](main/boards/tribot-ai/persona.txt) vào phần giới thiệu vai trò.
4. Gọi "Jarvis".

**Biến thành của bạn:** [thêm bài hát hoặc đổi từ đánh thức](main/boards/tribot-ai/README.md), hay [vẽ nhân vật riêng](mascots/README.md).

## Cách hoạt động

```mermaid
flowchart TB
    you(("Bạn")) -->|"Jarvis"| chip["ESP32-S3<br/>lọc tiếng loa<br/>từ đánh thức"]
    chip <-->|"giọng nói, qua Wi-Fi"| cloud["xiaozhi.me<br/>nhận dạng lời nói<br/>mô hình ngôn ngữ, giọng đọc"]
    chip --> act{"Bạn cần gì?"}
    act --> music["🎵 Trình phát nhạc"]
    act --> mem["🧠 Trí nhớ và công cụ"]
    act --> face["🍙 Engine mascot"]
    music -->|"phổ nhạc, nhịp"| face
    music -.->|"tham chiếu tiếng loa"| chip
```

Câu nào chắc chắn thì chip làm ngay khi nhận được lời. Còn lại để trợ lý quyết định, và trợ lý gọi cùng những chức năng đó dưới dạng công cụ [MCP](https://modelcontextprotocol.io). Xem thêm [Kiến trúc](docs/tribot/ARCHITECTURE.md) (tiếng Anh).

<details>
<summary><b>Các thư mục trong repo</b></summary>

| Đường dẫn | Nội dung |
|---|---|
| `main/boards/tribot-ai/` | Board, âm thanh và lọc tiếng loa, engine mascot, trí nhớ, nhắc việc, tự chăm sóc |
| `main/music/` | Hiểu yêu cầu, sở thích, nguồn nhạc, trình phát |
| `mascots/` | Nhân vật nguyên bản "Ú" và cách làm gói hình |
| `benchmarks/` | Các bộ câu lệnh dùng để chấm điểm |
| `scripts/tests/` | Kiểm thử chạy trên máy tính |
| `docs/tribot/`, `docs/research/`, `docs/tricare/` | Kiến trúc, số đo, an toàn |
| Phần còn lại | XiaoZhi ESP32, thêm vài điểm nối nhỏ |

</details>

## Những bài toán khó

Khoảng 9.000 dòng C++ là phần viết mới của dự án này. Bốn bài toán tốn công nhất:

| Bài toán | Cách giải | Hiệu quả đo trên board |
|---|---|---|
| Mạch khuếch đại không gửi tín hiệu về chip, nên nhạc của chính robot át mất từ đánh thức | [Chép lại từng bộ đệm loa](main/boards/tribot-ai/echo_reference.cc) khi driver I2S gửi xong, đổi tần số rồi căn khớp với micro | Lọc bớt khoảng 46 dB tiếng nhạc; nghe được 25/40 lần gọi, cao nhất trong các từ đã thử |
| Lệnh nhạc nào cũng hỏi máy chủ thì chậm | [Bộ luật cho câu nói tiếng Việt](main/music/music_intent.cc) làm ngay, nhưng chỉ khi chắc chắn | Bài trong máy phát sau chưa tới 0,1 giây; 127 lần tự làm trên các bộ câu, không lần nào sai, nhưng phần lớn bộ câu cũng được dùng để chỉnh luật |
| Wi-Fi, TLS, âm thanh và đồ họa dùng chung 512 KB RAM trong | Đưa bộ đệm và stack lớn sang PSRAM, dùng lại một kết nối, chỉ vẽ phần màn hình thay đổi | Khi thử chưa lúc nào còn dưới 33 KB trống, thấp nhất là lúc khởi động |
| Câu trả lời ngắn bị chìm trong tiếng ồn của micro | Khử ồn nhẹ và bù độ to, [chỉ cho giọng gửi lên máy chủ](main/audio/engines/afe_audio_engine.cc) | Hiểu 5/6 câu thay vì 4/8, mẫu còn nhỏ |

Những cách đã thử mà không được cũng ghi lại trong [phần số đo](docs/research/HARDWARE_BASELINE.md).

## Kết quả đo

Đo trên board ngày 24/12/2026. Giọng thử là giọng máy đọc trộn vào tín hiệu micro, nên kết quả với người thật trong phòng sẽ khác. [Toàn bộ số liệu và cách đo](docs/research/HARDWARE_BASELINE.md).

| Phép thử | Kết quả |
|---|---|
| Gọi khi yên tĩnh | **8/8** |
| Gọi khi đang phát nhạc, âm lượng 60 và 90 | **25/40**; cụm từ tự đặt ban đầu được 11 |
| Đánh thức nhầm | không có trong 60 giây nhạc |
| Ngắt lời khi robot đang nói | 5/19 lần gọi, chưa ổn định |
| Hiểu câu trả lời ngắn, nói gần micro | 5/6 khi bật khử ồn, 4/8 khi tắt; nói nhỏ thì 0/5 |
| Lệnh nhạc chưa từng thấy | 43,6% và 55,1%, trước khi dùng các câu sai để sửa luật |
| Mascot | 11 đến 18 khung hình/giây, khoảng 10 khi có nhạc; chưa đạt mục tiêu 20 |
| Bộ xử lý khi phát nhạc | 68% và 45% của hai nhân |

## Giới hạn và quyền riêng tư

> [!IMPORTANT]
> Sau từ đánh thức, **giọng nói của bạn được gửi lên máy chủ xiaozhi.me** để nhận dạng và soạn câu trả lời. Mất Internet thì robot không trò chuyện được.

- Sở thích, ghi nhớ và nhật ký nằm trên chip nhưng **chưa được mã hóa**. Phần trợ lý tra cứu để trả lời bạn sẽ đi qua máy chủ.
- Nhiều bài nhạc Việt phổ biến chưa có nguồn miễn phí nào cho phép phát trọn bài. Bạn có thể lưu khoảng 25 bài Opus mà mình có quyền dùng.
- Bộ nhớ được dành cho nhạc nên không cập nhật firmware qua Wi-Fi được, chỉ qua dây USB.
- Các số đo từ đánh thức dùng giọng máy đọc. Giọng thật của chủ robot hiện được nhận kém hơn nhiều, nhất là khi có nhạc: 0/8 lần ở âm lượng 90. Khi đó hãy bấm nút BOOT.
- TriBot **không phải thiết bị y tế hay tâm lý**, không chẩn đoán hay điều trị, và bộ nhận câu nguy hiểm trên chip còn bỏ sót nhiều. Hãy đọc [an toàn và quyền riêng tư](docs/tricare/SAFETY.md).
- Hãy nói to và gần micro. Khi thử, máy chủ hay nghe sai hoặc bỏ qua câu rất ngắn như "số hai", nên danh sách bài còn chọn được bằng nút BOOT.
- Chưa thử chạy liên tục nhiều ngày.

## Xử lý sự cố

<details>
<summary><b>Robot không nghe "Jarvis"</b></summary>

Kiểm tra chân L/R của micro đã nối GND và WS, SCK, SD không bị đảo. Khi đang phát nhạc, giảm âm lượng còn khoảng 60 và gọi to, gần robot.
</details>

<details>
<summary><b>Danh sách bài hiện ra nhưng robot không phản ứng khi tôi trả lời</b></summary>

Chỉ nói khi dòng đầu ghi "Đang nghe bạn". Để quạt, kể cả quạt laptop, xa micro. Hoặc bấm BOOT để xuống dòng rồi giữ một giây để mở bài.
</details>

<details>
<summary><b>Màn hình trắng, sai màu hoặc ngược hình</b></summary>

Màn hình trắng thường do lỏng dây RST, DC hoặc CS. Các mô-đun ST7735 không giống hệt nhau: nếu sai màu hay ngược hình, sửa các giá trị `DISPLAY_*` trong `main/boards/tribot-ai/config.h` rồi build lại.
</details>

<details>
<summary><b>Không có tiếng</b></summary>

Kiểm tra DIN, BCLK, LRC và chân VIN của mạch khuếch đại có đủ 5 V. Sau đó bảo robot tăng âm lượng.
</details>

<details>
<summary><b>Muốn đổi mạng Wi-Fi</b></summary>

Khởi động lại robot và nhấn BOOT trong lúc nó đang khởi động. Đừng giữ BOOT ngay lúc reset, vì chip sẽ vào chế độ nạp.
</details>

<details>
<summary><b>Robot xưng tên khác</b></summary>

Tính cách lấy từ phần giới thiệu vai trò trên xiaozhi.me. Dán `persona.txt` vào đó, lưu rồi khởi động lại robot.
</details>

<details>
<summary><b>Sửa sdkconfig.tribot mà không thấy thay đổi</b></summary>

Xóa `sdkconfig` rồi build lại. Nếu đổi từ đánh thức thì phải nạp lại toàn bộ, vì mô hình nằm trong phân vùng `assets`.
</details>

Vẫn chưa được? [Tạo issue](../../issues/new/choose).

## Phát triển

```sh
sh scripts/tests/run_tribot_tests.sh   # không cần board; dùng g++ hoặc CXX; Python cần Pillow
```

Mỗi lần mã thay đổi, GitHub chạy các kiểm thử này kèm bộ dò lỗi bộ nhớ, 1.275 câu lệnh tiếng Việt với ngưỡng điểm tối thiểu, kiểm tra định dạng và build trọn firmware.

- [Đóng góp](CONTRIBUTING.md) · [Bảo mật](.github/SECURITY.md) · [Lộ trình](docs/ROADMAP.md) · [Các thay đổi](CHANGELOG.md)
- [So sánh với 45 dự án liên quan](docs/research/COMPETITOR_AUDIT.md)
- [README gốc của XiaoZhi](README_xiaozhi.md)

## Ghi công và giấy phép

Cảm ơn dự án [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) cùng những người đóng góp, và Espressif với ESP-IDF, ESP-SR.

[MIT](LICENSE), giống XiaoZhi và giữ nguyên thông báo bản quyền gốc. Một số thành phần có điều khoản riêng, ví dụ ESP-SR chỉ được dùng trên chip Espressif. Xem [danh sách bên thứ ba](docs/tribot/THIRD_PARTY.md).
