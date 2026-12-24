// Host test for the TriBot logic that needs no hardware. Exits with the number of failures.
#include <cstdio>

#include "bond.h"
#include "hls_stream.h"
#include "music_intent.h"
#include "music_match.h"
#include "music_taste.h"
#include "reminders.h"

static int failures = 0;
#define CHECK(condition) \
    do { if (!(condition)) { failures++; printf("line %d: %s\n", __LINE__, #condition); } } while (0)

static bool Asks(const char* speech, const char* title) { return music::FindRequest(speech, title) >= 0; }

static MusicTrack Track(const char* title, const char* artist, const char* url = "https://x/1") {
    MusicTrack track;
    track.title = title;
    track.artist = artist;
    track.url = url;
    return track;
}

static void TestTaste() {
    constexpr int64_t kDay = 86400;
    const int64_t now = 20000 * kDay + 3600;
    MusicTaste taste;
    CHECK(taste.Last() == nullptr && taste.Favorites().empty() && taste.ArtistScore("Jack") == 0);
    taste.Record(Track("Sóng Gió", "Jack, K-ICM", ""), 100, now - kDay);
    taste.Record(Track("Hồng Nhan", "Jack"), 100, now);
    taste.Record(Track("Lạc Trôi", "Sơn Tùng M-TP"), 5, now + 1);
    CHECK(taste.Last()->title == "Lạc Trôi");
    CHECK(taste.Favorites().size() == 2);
    CHECK(taste.Yesterday(now).size() == 1 && taste.Yesterday(now)[0].title == "Sóng Gió");
    CHECK(taste.ArtistScore("J97") > 0 && taste.ArtistScore("Sơn Tùng") < 0);
    // Hearing it again today does not hide that it was played yesterday.
    taste.Record(Track("song gio", "Jack", ""), 100, now + 2);
    CHECK(taste.entries().size() == 3 && taste.Yesterday(now).size() == 1);
    taste.SetOpinion(Track("Hồng Nhan", "Jack"), -1, now);
    CHECK(taste.IsDisliked(Track("Hong Nhan", "Jack - J97")) && taste.Favorites().size() == 1);
    std::vector<MusicTrack> tracks = {Track("Hồng Nhan", "Jack"), Track("A", "Sơn Tùng M-TP"), Track("B", "Jack")};
    taste.Rank(tracks);
    CHECK(tracks.size() == 2 && tracks[0].title == "B");

    MusicTaste copy;
    copy.Load(taste.Save());
    CHECK(copy.Save() == taste.Save() && copy.entries().size() == 3);
    copy.Load("rubbish\n\n1\t2\t3\n");
    CHECK(copy.entries().empty());
    for (int i = 0; i < 100; i++) {
        taste.Record(Track(("Bài số " + std::to_string(i)).c_str(), "Ai đó",
                           ("https://example.com/" + std::string(200, 'a')).c_str()), 100, now + 10 + i);
    }
    CHECK(taste.entries().size() <= MusicTaste::kMaxEntries && taste.Save().size() <= MusicTaste::kMaxText);
    CHECK(taste.IsDisliked(Track("Hồng Nhan", "Jack")));  // Opinions outlive plays
    CHECK(taste.Last()->title == "Bài số 99");
    taste.Clear();
    CHECK(taste.Save().empty());
}

static void TestHls() {
    auto master = music::ParseHls("#EXTM3U\r\n#EXT-X-STREAM-INF:BANDWIDTH=1\r\nlist.m3u8\r\n", "https://a.vn/live/p.m3u8?x=/y");
    CHECK(master.variant == "https://a.vn/live/list.m3u8" && master.segments.empty());
    auto media = music::ParseHls("#EXTM3U\n#EXT-X-MEDIA-SEQUENCE:42\n#EXTINF:10,\na.aac\n#EXTINF:10,\n/b.aac\n"
                                 "#EXTINF:10,\nhttps://c.vn/c.aac\n", "https://a.vn/live/list.m3u8");
    CHECK(media.sequence == 42 && media.variant.empty() && !media.ended && media.segments.size() == 3);
    CHECK(media.segments[0] == "https://a.vn/live/a.aac" && media.segments[1] == "https://a.vn/b.aac" &&
          media.segments[2] == "https://c.vn/c.aac");
    CHECK(music::ParseHls("", "https://a.vn/").segments.empty());
}

static void TestArtists() {
    CHECK(music::SameArtist("Jack", "Jack, K-ICM") && music::SameArtist("J97", "Jack - J97"));
    CHECK(music::SameArtist("ICM", "Jack & K-ICM") && music::SameArtist("Sơn Tùng", "Son Tung M-TP Official"));
    CHECK(!music::SameArtist("Jack", "Jack Johnson") && !music::SameArtist("", "") && !music::SameArtist("Vũ", "Vũ Cát Tường"));
    using Kind = music::Intent::Kind;
    CHECK(music::ParseIntent("Mở nhạc Jack").kind == Kind::kArtist);
    CHECK(music::ParseIntent("").kind == Kind::kNone && music::ParseIntent("mở").kind == Kind::kNone);
    CHECK(music::ParseIntent("Tôi hay nghe nhạc lúc lái xe").kind != Kind::kFavorites);
    CHECK(music::Match({"Sóng Gió", ""}, "Sóng Gió", "Jack") > music::Match({"Sống Giỏ", ""}, "Sóng Gióo", "Jack"));
}

int main() {
    TestTaste();
    TestHls();
    TestArtists();
    // Sentences taken from real use of the robot
    CHECK(Asks("Mở bài sóng gió liền cho tôi", "Sóng Gió"));
    CHECK(Asks("Tôi muốn nghe bài sóng gió của anh Jack", "Sóng Gió"));
    CHECK(Asks("Mở cho tôi bài bạch phận liền đi", "Bạc Phận"));
    CHECK(Asks("Mở bài sao em vô tình đi", "Sao Em Vô Tình"));
    CHECK(!Asks("Con của anh Jack Jay chín mươi bảy hát bài Sóng gió", "Sóng Gió"));
    CHECK(!Asks("Bài sóng gió là của ai", "Sóng Gió"));
    CHECK(!Asks("Bạn nghe bài sóng gió chưa", "Sóng Gió"));
    CHECK(!Asks("Đừng mở bài sóng gió", "Sóng Gió"));
    CHECK(!Asks("Mở bài bạc phận", "Sóng Gió"));
    CHECK(!Asks("Mở", "Sóng Gió"));
    CHECK(!Asks("", "Sóng Gió"));
    CHECK(music::Fold("Đen Vâu – ƯƠNG ẾỆ ỹ") == "den vau uong ee y");
    CHECK(music::Match({"Lạc Trôi", "Sơn Tùng"}, "Lạc Trôi (Remix)", "Sơn Tùng M-TP") == 0);
    CHECK(music::Match({"Lạc Trôi", ""}, "Lac Troi - Son Tung M-TP", "Toronono") == 0);
    CHECK(music::Match({"Lạc Trôi", "Sơn Tùng M-TP"}, "LẠC TRÔI", "Son Tung M-TP Official") > 0);

    constexpr int64_t kDay = 86400;
    const int64_t noon = 20000 * kDay + 12 * 3600;
    ReminderBook book;
    CHECK(book.Add(noon, 10, "", false, "uống nước") == 1);
    CHECK(book.Add(noon, 0, "06:30", true, "dậy") == 2);
    CHECK(book.items()[1].due == 20001 * kDay + 6 * 3600 + 1800);
    CHECK(book.Add(noon, 0, "12:00", false, "x") == 3 && book.items()[2].due == noon + kDay);
    CHECK(book.Cancel(3) && !book.Cancel(3));
    for (const char* bad : {"", "24:00", "7", "12:60", "ab:cd", "1:2", "123:00", ":30"}) {
        CHECK(book.Add(noon, 0, bad, false, "x") == 0);
    }
    CHECK(book.Add(noon, 5, "", false, "") == 0);
    CHECK(book.TakeDue(noon + 599).empty());
    auto due = book.TakeDue(noon + 600);
    CHECK(due.size() == 1 && due[0].text == "uống nước" && book.items().size() == 1);
    due = book.TakeDue(book.items()[0].due + 5);
    CHECK(due.size() == 1 && book.items()[0].due == 20002 * kDay + 6 * 3600 + 1800);
    // Switched off for three days: a daily alarm is not rung hours late, a single one still is.
    book.Add(noon, 30, "", false, "gọi mẹ");
    due = book.TakeDue(noon + 4 * kDay);
    CHECK(due.size() == 1 && due[0].text == "gọi mẹ");
    CHECK(book.items().size() == 1 && book.items()[0].due == 20005 * kDay + 6 * 3600 + 1800);
    ReminderBook restored;
    restored.Restore(book.items());
    CHECK(restored.Add(noon, 1, "", false, std::string(119, 'a') + "ệ") > 2);
    CHECK(restored.items().back().text == std::string(119, 'a'));
    while (restored.Add(noon, 1, "", false, "x") != 0) {
    }
    CHECK(restored.items().size() == ReminderBook::kMaxReminders);

    Bond bond;
    bond.Restore({}, noon);
    CHECK(bond.GetMood(noon) == Bond::Mood::kCalm);
    CHECK(bond.GetMood(noon + 5 * 3600) == Bond::Mood::kLonely);
    CHECK(bond.GetMood(noon + 11 * 3600) == Bond::Mood::kSleepy);
    int levels = 0;
    for (int i = 0; i < 100; i++) {
        levels += bond.OnTalk(noon);
    }
    CHECK(levels == 1 && bond.state().points == 40 && bond.level() == 1);
    CHECK(bond.GetMood(noon + 60) == Bond::Mood::kHappy);
    bond.OnTalk(noon + kDay);
    CHECK(bond.state().streak == 2 && bond.DaysTogether(noon + kDay) == 2);
    bond.OnTalk(noon + 5 * kDay);
    CHECK(bond.state().streak == 1 && bond.DaysTogether(noon + 5 * kDay) == 6);

    printf("%d failures\n", failures);
    return failures;
}
