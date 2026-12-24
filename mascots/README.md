# Mascot của TriBot

Engine hoạt ảnh (`main/boards/tribot-ai/mascot_*`) tách khỏi hình ảnh. Muốn đổi nhân vật thì đổi pack, không sửa mã.

- `banh_u/`: **Ú**, mascot nguyên bản, vẽ hoàn toàn bằng `scripts/draw_mascot.py`, giấy phép MIT như dự án.
- `custom/`: pack của riêng bạn. Git bỏ qua thư mục này. Nếu có `custom/mascot.pack`, bản build sẽ dùng nó.

## Dùng hình của bạn

1. Cắt nền trắng: `python scripts/cut_stickers.py anh1.png anh2.png mascots/custom` (cần Pillow).
2. Viết `mascots/custom/manifest.json`:

```json
{
  "name": "Tên", "author": "Tác giả", "license": "Quyền sử dụng",
  "expressions": {"neutral": "anh1.png", "laugh": "cuoi.gif"}
}
```

3. Đóng gói: `python scripts/pack_mascot.py mascots/custom`
4. `idf.py reconfigure build`, rồi nạp `build/generated_assets.bin` tại `0x800000`.

PNG, WebP và GIF đều được. Tối đa 128 KB mỗi pack, 24 khung hình mỗi GIF. Chỉ `neutral` là bắt buộc; biểu cảm thiếu sẽ dùng biểu cảm gần nhất. Hình nguyên khối nhún nhảy, co giãn và nghiêng được, nhưng không chớp mắt hay nhép miệng. Muốn có thì tách lớp như `banh_u/manifest.json`.

Tên biểu cảm: neutral, happy, laugh, sad, cry, angry, rage, love, shy, surprised, shocked, think, idea, wink, cool, relaxed, yummy, kiss, proud, sleepy, sleep, silly, confused, listen, care, cheer, encourage, greet, sing, groove, vibe, worry, dizzy, peek, blanket, hush.

`care`, `relaxed`, `neutral`, `listen`, `encourage`, `sad` xuất hiện cả khi người dùng đang buồn: đừng dùng hình chế giễu hay bạo lực cho các tên này.

## Quyền sử dụng

Bạn chịu trách nhiệm về quyền dùng hình trong pack của mình. Nhân vật Hazen ("Trứng Bắc Thảo Xanh") đã được tìm hiểu ngày 24/12/2026: chưa tìm thấy tác giả hay giấy phép ([một bài tổng hợp](https://cellphones.com.vn/sforum/meme-trung-bac-thao-xanh) cũng ghi chưa xác nhận được tác giả). Vì vậy hình Hazen không nằm trong repository.
