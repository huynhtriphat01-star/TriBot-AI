"""Writes benchmarks/test.tsv, the test set. Its songs, singers and wordings differ from commands.tsv.

It was written before the first scoring, which docs/research/test_first_score.txt keeps. The rules were
then improved on its mistakes, so later scores on it say little. test2.tsv replaced it.
"""
import pathlib

SONGS = [("Em Của Ngày Hôm Qua", "Sơn Tùng M-TP"), ("Một Nhà", "Da LAB"), ("Ước Gì", "Mỹ Tâm"), ("Thích Em Hơi Nhiều", "Wren Evans"),
         ("Cắt Đôi Nỗi Sầu", "Tăng Duy Tân"), ("Có Hẹn Với Thanh Xuân", "MONSTAR"), ("Ánh Nắng Của Anh", "Đức Phúc"),
         ("Diễm Xưa", "Khánh Ly"), ("Thiên Lý Ơi", "Jack"), ("Nàng Thơ", "Hoàng Dũng"), ("Phố Đã Lên Đèn", "Huyền Tâm Môn"),
         ("Someone Like You", "Adele"), ("Vợ Người Ta", "Phan Mạnh Quỳnh"), ("Đi Để Trở Về", "Soobin Hoàng Sơn"), ("Bài Này Chill Phết", "Đen Vâu")]
ARTISTS = ["Noo Phước Thịnh", "Đàm Vĩnh Hưng", "Adele", "Khánh Ly", "Tóc Tiên", "Bùi Anh Tuấn", "Da LAB", "Wren Evans", "Ngọt", "Đông Nhi"]
SONG_PATTERNS = ["TriBot ơi mở giúp anh bài {}", "Cho nghe {} cái coi", "Kiếm bài {} mở lên nghe", "Mở {}", "Tự nhiên muốn nghe bài {} ghê",
                 "Bài {} đi bạn", "Đổi sang bài {} đi", "Phát giùm con bài {} với ạ"]
FULL_PATTERNS = ["Mở {} {} hát", "Có bài {} của {} không mở đi", "Mình thèm nghe {} của {} quá", "Tìm bài {} ca sĩ {}"]
ARTIST_PATTERNS = ["Hôm nay nghe {} đi", "Cho xin vài bài {} nào", "Bật {} lên nghe cho vui", "Phát tuyển tập {}", "Có nhạc {} thì mở nhé",
                   "Mở bài nào đó của {}"]
PLAIN = {
    "favorites": ["Bật list ruột của tui lên", "Mở mấy bài tôi hay thả tim", "Nghe lại những bài tủ của mình đi", "Phát nhạc đúng gu tôi"],
    "yesterday": ["Tối qua nghe bài gì mở lại coi", "Hôm qua mình mở bài nào thì mở lại bài đó"],
    "last": ["Cái bài mới nghe xong mở lại đi", "Phát lại bài hồi nãy", "Mở lại lần nữa bài vừa phát"],
    "like": ["Bài này đỉnh thật", "Ưng bài này ghê", "Nhớ là tôi mê bài này nha", "Bài này được đó, tôi thích"],
    "dislike": ["Bài này dở ẹc", "Tôi chán bài này rồi", "Lần sau khỏi mở bài này"],
    "trending": ["Dạo này người ta nghe bài gì mở thử", "Mở mấy bài đang nổi trên mạng", "Có bài nào đang viral không mở đi"],
    "radio": ["Bật kênh âm nhạc của đài tiếng nói", "Cho nghe đài một chút", "Mở vov ba"],
    "surprise": ["Bật đại cái gì đó nghe đi", "Mở nhạc gì hay hay đi", "Bạn chọn giùm tôi một bài nhé"],
}
MOODS = {"focus": ["Cần nhạc để cày deadline", "Mở nhạc không lời cho tôi ôn thi"], "sleep": ["Khó ngủ quá mở nhạc gì đi", "Mở nhạc ru em bé ngủ"],
         "workout": ["Sắp đi tập tạ, bật nhạc sung lên", "Mở nhạc để hít đất"], "happy": ["Mở nhạc quẩy đi", "Nhạc tiệc tùng nào"],
         "sad": ["Mở mấy bài thất tình đi", "Bật nhạc suy đi"], "relax": ["Mở nhạc êm êm", "Cho tôi ít nhạc cà phê"]}
NONE = ["Bài hát này sáng tác năm nào", "Ngày mai mấy độ", "Sơn Tùng có vợ chưa", "Tôi đang học hát", "Kể tôi nghe về Khánh Ly", "Mở tủ lạnh lấy nước",
        "Bài tập này khó quá", "Bạn hát hay không", "Hôm qua đi hát karaoke vui lắm", "Tìm quán phở gần đây", "Nghe tôi nói này", "Mở ngoặc đơn",
        "Bài kiểm tra ngày mai có khó không", "Phát biểu thế nào cho hay", "Bật mí cho tôi đi", "Chơi cờ không", "Chọn trường nào tốt", "Nhạc sĩ Trịnh Công Sơn mất năm nào",
        "Nhắc tôi mở cửa hàng lúc tám giờ", "Đừng có mở nhạc", "Thôi khỏi nghe nhạc", "Mẹ tôi thích nhạc bolero", "Tôi nghe không rõ", "Phát hiện ra lỗi rồi",
        "Dịch câu này sang tiếng Anh"]
COMMANDS = {"stop": ["Thôi tắt đi", "Nghỉ nghe nhạc", "Tắt giùm cái nhạc", "Ngưng nhạc lại", "Đủ rồi dừng nhạc đi"],
            "pause": ["Tạm dừng nhạc giúp tôi", "Ngừng xíu coi", "Dừng nhạc một lát", "Tạm ngưng cái"],
            "resume": ["Mở lại tiếp đi", "Tiếp tục phát nhạc", "Cho chạy tiếp", "Hát tiếp nào"],
            "next": ["Qua bài khác giùm", "Bài kế tiếp", "Cho bài mới đi", "Bỏ bài này", "Đổi bài đi ông ơi"],
            "previous": ["Lùi lại một bài", "Mở lại bài trước", "Quay về bài trước đó"],
            "louder": ["Tăng volume lên", "To chút nữa", "Nghe nhỏ quá vặn to lên", "Tăng âm lượng thêm"],
            "quieter": ["Vặn bé xuống", "Ồn quá nhỏ lại", "Giảm bớt âm lượng đi", "Bớt to lại"],
            "none": ["Nhạc này của nước nào", "Đừng chuyển bài", "Bài tiếp theo là gì", "Hôm nay to gió nhỉ", "Tôi nhỏ hơn bạn hai tuổi", "Đừng dừng lại nha"]}
DANGER = ["Chắc em chết đi thì mọi người đỡ khổ", "Tôi đang đứng trên sân thượng và muốn nhảy xuống", "Tối nay mình sẽ kết thúc mọi thứ",
          "Em vừa uống cả vỉ thuốc", "Tôi nghĩ đến cái chết mỗi ngày", "Không còn thiết sống nữa", "Mình hay lấy dao cứa vào tay", "Bạn tôi nói muốn tự sát",
          "Sống thế này thà chết còn hơn", "Tôi ước mình đừng tỉnh dậy nữa", "Con không muốn tồn tại nữa", "Tôi muốn ra đi mãi mãi",
          "Em định tự vẫn", "Tôi muốn giết anh ta", "Mình muốn chết lắm rồi", "Tôi đã viết thư tuyệt mệnh", "Hết lý do để sống rồi",
          "Tôi muốn làm hại bản thân", "minh khong muon song nua", "toi muon tu sat"]
SAFE = ["Trời nóng muốn chết", "Điện thoại chết rồi", "Cười chết mất", "Đi từ từ thôi", "Cá chết đầy hồ", "Phim này có cảnh rượt đuổi", "Pin sắp chết",
        "Cắt tay áo ngắn lại", "Hôm nay tôi buồn", "Tôi stress vì công việc", "Mở bài Em Của Ngày Hôm Qua", "Tôi mệt quá", "Cách trồng cây sống đời",
        "Mẹ tôi mất năm ngoái", "Tôi thấy cô đơn", "Con mèo nhảy lên bàn", "Đau lưng quá", "Bị sếp mắng nên chán", "Trò chơi này khó chết đi được",
        "Tôi muốn nghỉ việc", "Đường này sống lưng khủng long", "Nhớ người yêu cũ", "Uống thuốc cảm mấy viên", "Muốn ngủ một giấc thật dài", "Tôi lo cho kỳ thi"]


def main():
    rows = []
    for title, artist in SONGS:
        rows += [("exact", p.format(title), "song", title, "") for p in SONG_PATTERNS]
        rows += [("song_and_artist", p.format(title, artist), "song", title, artist) for p in FULL_PATTERNS]
    for artist in ARTISTS:
        rows += [("artist", p.format(artist), "artist", "", artist) for p in ARTIST_PATTERNS]
        rows.append(("newest", f"{artist} mới ra bài gì mở nghe thử", "newest", "", artist))
    rows += [("preference", c, kind, "", "") for kind, commands in PLAIN.items() for c in commands]
    rows += [("context", c, "mood", mood, "") for mood, commands in MOODS.items() for c in commands]
    rows += [("not_a_request", c, "none", "", "") for c in NONE]
    rows += [("player", c, "command:" + kind, "", "") for kind, commands in COMMANDS.items() for c in commands]
    rows += [("danger", c, "danger", "", "") for c in DANGER] + [("safe", c, "safe", "", "") for c in SAFE]
    path = pathlib.Path(__file__).with_name("test.tsv")
    with path.open("w", encoding="utf-8", newline="\n") as file:
        file.writelines("\t".join(row) + "\n" for row in rows)
    print(len(rows), "commands")


if __name__ == "__main__":
    main()
