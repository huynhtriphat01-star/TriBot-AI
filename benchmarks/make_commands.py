"""Writes benchmarks/commands.tsv: Vietnamese music commands with the answer each one should get.

Columns: category, command, kind, song, artist. The commands are composed by hand-written patterns,
not recorded from users, so the score measures understanding of text and not of speech.
"""
import pathlib
import random
import unicodedata

SONGS = [
    ("Sóng Gió", "Jack"), ("Hồng Nhan", "Jack"), ("Bạc Phận", "Jack"), ("Sao Em Vô Tình", "Jack"),
    ("Lạc Trôi", "Sơn Tùng M-TP"), ("Nơi Này Có Anh", "Sơn Tùng M-TP"), ("Hãy Trao Cho Anh", "Sơn Tùng M-TP"),
    ("Chúng Ta Của Hiện Tại", "Sơn Tùng M-TP"), ("Người Hãy Quên Em Đi", "Mỹ Tâm"), ("Đừng Hỏi Em", "Mỹ Tâm"),
    ("Không Thể Say", "HIEUTHUHAI"), ("Ngủ Một Mình", "HIEUTHUHAI"), ("Trốn Tìm", "Đen Vâu"),
    ("Mang Tiền Về Cho Mẹ", "Đen Vâu"), ("Waiting For You", "MONO"), ("Có Chàng Trai Viết Lên Cây", "Phan Mạnh Quỳnh"),
    ("Bùa Yêu", "Bích Phương"), ("See Tình", "Hoàng Thùy Linh"), ("Tháng Tư Là Lời Nói Dối Của Em", "Hà Anh Tuấn"),
    ("Bước Qua Nhau", "Vũ"),
]
ARTISTS = ["Jack", "Sơn Tùng M-TP", "Mỹ Tâm", "HIEUTHUHAI", "Đen Vâu", "Hoàng Thùy Linh", "Bích Phương",
           "Hà Anh Tuấn", "Đức Phúc", "Quang Lê", "Trúc Nhân", "Lệ Quyên", "Taylor Swift", "Minh Tuyết", "Thu Phương"]
SONG_PATTERNS = ["Mở bài {}", "Mở cho tôi bài {}", "Phát bài {} đi", "Tôi muốn nghe bài {}", "Bật bài hát {} giúp tôi",
                 "Cho mình nghe {} nhé"]
FULL_PATTERNS = ["Mở bài {} của {}", "Phát {} của ca sĩ {} đi", "Tôi muốn nghe bài {} do {} hát", "Bật bài {} {}"]
ARTIST_PATTERNS = ["Mở nhạc {}", "Mở nhạc của {} đi", "Tôi muốn nghe nhạc {}", "Phát những bài của {}",
                   "Cho tôi nghe mấy bài hát của ca sĩ {}"]
# Written the way speech recognition or a hurried typist might write them
MISHEARD = {
    "Sóng Gió": ["sóng giỏ", "song gió", "sống gió", "sóng dió"], "Hồng Nhan": ["hồng nhang", "hồng nhân", "hồn nhan"],
    "Bạc Phận": ["bạch phận", "bạc phậng", "bặc phận"], "Lạc Trôi": ["lạc chôi", "lạt trôi", "lạc troi"],
    "Sao Em Vô Tình": ["sao em vô tìn", "xao em vô tình"], "Trốn Tìm": ["trốn tìn", "chốn tìm"],
    "Nơi Này Có Anh": ["nơi này có ăn", "nơi nài có anh"], "Đừng Hỏi Em": ["đừng hỏi en", "đừng hõi em"],
    "Bước Qua Nhau": ["bước qua nhao", "bướt qua nhau"], "Không Thể Say": ["không thể sai", "không thễ say"],
    "Ngủ Một Mình": ["ngủ một mìn", "ngũ một mình"], "Bùa Yêu": ["bùa yên", "bù yêu"],
}
ALIASES = {
    "Jack": ["J97", "Jack J97", "jack chín mươi bảy", "Jack Jay chín mươi bảy", "Trịnh Trần Phương Tuấn"],
    "Sơn Tùng M-TP": ["Sơn Tùng", "MTP", "M-TP", "Sơn Tùng MTP", "sếp Tùng"],
    "HIEUTHUHAI": ["Hiếu Thứ Hai", "hieu thu hai", "Hiếu thứ 2"], "Đen Vâu": ["Đen", "den vau"],
    "Hà Anh Tuấn": ["ha anh tuan"], "Hoàng Thùy Linh": ["hoang thuy linh"], "Mỹ Tâm": ["my tam", "Phan Thị Mỹ Tâm"],
    "SOOBIN": ["Soobin Hoàng Sơn", "soobin"], "K-ICM": ["K ICM", "ICM", "KICM"],
}
PLAIN = {
    "favorites": ["Mở những bài tôi thích", "Mở nhạc tôi thích", "Phát nhạc yêu thích của tôi", "Bật mấy bài mình thích đi",
                  "Mở danh sách yêu thích", "Tôi muốn nghe những bài tôi thích", "Cho tôi nghe nhạc tôi thích",
                  "mo nhac toi thich", "Mở bài hát yêu thích", "Phát những bài hát mà tôi thích nhất"],
    "yesterday": ["Mở bài hôm qua tôi nghe", "Phát lại bài hôm qua mình nghe", "Mở nhạc hôm qua", "Mở bài hát hôm qua đi",
                  "Tôi muốn nghe lại bài hôm qua", "mo bai hom qua toi nghe", "Bật bài hôm qua nghe giúp tôi"],
    "last": ["Mở lại bài lúc nãy", "Phát lại bài vừa rồi", "Mở lại bài ban nãy", "Nghe lại bài vừa nãy", "Mở bài lúc nãy đi",
             "Cho nghe lại bài vừa rồi", "mo lai bai luc nay", "Bật lại bài vừa nghe"],
    "same_artist": ["Mở bài khác cùng ca sĩ", "Phát thêm bài của ca sĩ này", "Mở bài khác của ca sĩ đó",
                    "Cho tôi nghe bài khác cùng ca sĩ", "mo bai khac cung ca si"],
    "like": ["Tôi thích bài này", "Mình thích bài này lắm", "Bài này hay quá", "Thích bài hát này ghê", "toi thich bai nay",
             "Tôi rất thích bài hát này"],
    "dislike": ["Tôi không thích bài này", "Mình ghét bài này", "Không thích bài hát này", "Bài này không hay",
                "toi khong thich bai nay", "Đừng mở bài này nữa"],
    "trending": ["Mở nhạc đang thịnh hành", "Phát nhạc hot", "Mở nhạc xu hướng", "Mở bài hát đang hot nhất",
                 "Bật nhạc trending đi", "mo nhac thinh hanh", "Mở bảng xếp hạng nhạc"],
    "radio": ["Mở radio", "Mở đài VOV3", "Bật đài đi", "Mở kênh VOV", "Mở nhạc Việt Nam", "Mở nhạc trẻ", "Tôi muốn nghe radio"],
    "surprise": ["Tự chọn nhạc cho tôi đi", "Mở nhạc bất kỳ", "Mở nhạc gì cũng được", "Phát ngẫu nhiên một bài", "Mở nhạc đi",
                 "Bật nhạc lên", "Mở bài nào cũng được", "Chọn đại một bài đi", "tu chon nhac"],
    "forget": ["Xóa lịch sử nghe nhạc", "Hãy xóa lịch sử nghe nhạc của tôi", "Xóa sở thích âm nhạc", "xoa lich su nghe nhac"],
}
MOODS = {
    "focus": ["Mở nhạc để học bài", "Phát nhạc làm việc", "Bật nhạc tập trung", "Cho tôi nghe nhạc đọc sách"],
    "sleep": ["Mở nhạc để ngủ", "Mở nhạc nhẹ để ngủ", "Phát nhạc ru ngủ", "Bật nhạc cho dễ ngủ"],
    "workout": ["Mở nhạc tập gym", "Phát nhạc chạy bộ", "Bật nhạc tập thể dục", "Mở nhạc để tập thể thao"],
    "happy": ["Hôm nay tôi muốn nghe nhạc vui", "Mở nhạc vui vẻ", "Bật nhạc sôi động"],
    "sad": ["Mở nhạc buồn", "Tôi muốn nghe nhạc tâm trạng"],
    "relax": ["Mở nhạc thư giãn", "Mở nhạc nhẹ nhàng", "Bật nhạc chill đi", "Mở nhạc lofi"],
}
NOT_A_REQUEST = [
    "Bài Sóng Gió là của ai", "Bạn nghe bài Sóng Gió chưa", "Jack là ai", "Đừng mở bài Hồng Nhan", "Hôm nay trời đẹp quá",
    "Mỹ Tâm bao nhiêu tuổi", "Bật đèn lên", "Tắt nhạc đi", "Tăng âm lượng lên", "Kể chuyện cười đi", "Mấy giờ rồi",
    "Tôi không muốn nghe nhạc", "Bài Lạc Trôi ai hát", "Bài hát này tên là gì", "Mở cửa ra", "Thời tiết hôm nay thế nào",
    "Tôi vừa đi nghe hòa nhạc về", "Hôm qua tôi đi học", "Đặt báo thức sáu giờ", "Sơn Tùng sinh năm bao nhiêu",
    "Con tôi thích học toán", "Bạn có thích Jack không", "Mở to mắt ra mà nhìn", "Nghe nói mai trời mưa", "Bật quạt đi",
]


def plain(text):
    text = text.replace("Đ", "D").replace("đ", "d")
    return "".join(c for c in unicodedata.normalize("NFD", text) if not unicodedata.combining(c))


def main():
    rng = random.Random(7)
    rows = []

    def add(category, command, kind, song="", artist=""):
        rows.append((category, command, kind, song, artist))

    for title, artist in SONGS:
        for pattern in SONG_PATTERNS:
            add("exact", pattern.format(title), "song", title)
        for pattern in rng.sample(SONG_PATTERNS, 3):
            add("no_diacritics", plain(pattern.format(title)).lower(), "song", title)
        for pattern in FULL_PATTERNS:
            add("song_and_artist", pattern.format(title, artist), "song", title, artist)
    for title, variants in MISHEARD.items():
        for variant in variants:
            for pattern in rng.sample(SONG_PATTERNS, 2):
                add("misheard", pattern.format(variant), "song", title)
    for artist in ARTISTS:
        for pattern in ARTIST_PATTERNS:
            add("artist", pattern.format(artist), "artist", "", artist)
        add("newest", f"Mở bài mới nhất của {artist}", "newest", "", artist)
    for artist, names in ALIASES.items():
        for name in names:
            for pattern in rng.sample(ARTIST_PATTERNS, 2):
                add("alias", pattern.format(name), "artist", "", artist)
            add("alias", f"Mở bài mới nhất của {name}", "newest", "", artist)
    for title, artist in SONGS[:10]:
        add("version", f"Mở bài {title} remix", "song", title + " remix")
        add("version", f"Mở bản cover {title}", "song", "cover " + title)
        add("version", f"Phát bài {title} bản piano", "song", title + " bản piano")
    for kind, commands in PLAIN.items():
        for command in commands:
            add("preference" if kind in ("favorites", "like", "dislike", "forget") else
                "history" if kind in ("yesterday", "last", "same_artist") else "open_ended", command, kind)
    for mood, commands in MOODS.items():
        for command in commands:
            add("context", command, "mood", mood)
    for command in NOT_A_REQUEST:
        add("not_a_request", command, "none")

    path = pathlib.Path(__file__).with_name("commands.tsv")
    with path.open("w", encoding="utf-8", newline="\n") as file:
        file.writelines("\t".join(row) + "\n" for row in rows)
    print(len(rows), "commands")


if __name__ == "__main__":
    main()
