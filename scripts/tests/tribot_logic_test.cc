// Host test for the TriBot logic that needs no hardware. Exits with the number of failures.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <set>
#include <string>
#include <vector>

#include "bond.h"
#include "care_knowledge.h"
#include "care_safety.h"
#include "echo_reference.h"
#include "guided_exercise.h"
#include "hls_stream.h"
#include "mascot_director.h"
#include "mascot_engine.h"
#include "mood_journal.h"
#include "music_intent.h"
#include "music_match.h"
#include "music_menu.h"
#include "music_taste.h"
#include "reminders.h"
#include "sound_meter.h"
#include "user_memory.h"

static int failures = 0;
#define CHECK(condition)                                   \
    do {                                                   \
        if (!(condition)) {                                \
            failures++;                                    \
            printf("line %d: %s\n", __LINE__, #condition); \
        }                                                  \
    } while (0)

static bool Asks(const char* speech, const char* title) {
    return music::FindRequest(speech, title) >= 0;
}

static MusicTrack Track(const char* title, const char* artist, const char* url = "https://x/1") {
    MusicTrack track;
    track.title = title;
    track.artist = artist;
    track.url = url;
    return track;
}

// Flash may hold half a write, and servers may send anything. Nothing may crash; a sanitizer build
// also reports reads outside a buffer.
static void TestDamagedInput() {
    const std::string valid =
        "3\t60\t\tmón ăn\tphở bò\t1700000000\t0\n"
        "#EXTM3U\n#EXT-X-MEDIA-SEQUENCE:12\n#EXT-X-STREAM-INF:BANDWIDTH=1\n/a.m3u8\nb.aac\n"
        "Mở bài số mười hai của Sơn Tùng và mix 1 với 3\n";
    uint32_t seed = 1;
    const auto random = [&seed]() { return (seed = seed * 1664525 + 1013904223) >> 8; };
    const music::Menu menu({Track("Sóng Gió", "Jack, K-ICM"), Track("Lạc Trôi", "Sơn Tùng M-TP")});
    for (int round = 0; round < 3000; round++) {
        std::string text = valid;
        for (int i = 0; i < 1 + round % 12; i++) {
            text[random() % text.size()] = static_cast<char>(random());
        }
        text = text.substr(random() % text.size(), random() % 200);
        MusicTaste taste;
        taste.Load(text);
        taste.Load(taste.Save());
        CHECK(taste.entries().size() <= MusicTaste::kMaxEntries);
        UserMemory memory;
        memory.Load(text);
        memory.Recall(text, 1700000000);
        MoodJournal journal;
        journal.Load(text);
        music::ParseHls(text, "https://x/live/list.m3u8");
        music::ParseIntent(text);
        music::ParseCommand(text);
        care::SpeaksOfDanger(text);
        music::Menu copy = menu;
        const auto choice = copy.Choose(text);
        for (const auto& group : choice.groups) {
            for (const size_t song : group) {
                CHECK(song < 2);
            }
        }
    }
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
    std::vector<MusicTrack> tracks = {Track("Hồng Nhan", "Jack"), Track("A", "Sơn Tùng M-TP"),
                                      Track("B", "Jack")};
    taste.Rank(tracks);
    CHECK(tracks.size() == 2 && tracks[0].title == "B");

    MusicTaste copy;
    copy.Load(taste.Save());
    CHECK(copy.Save() == taste.Save() && copy.entries().size() == 3);
    copy.Load("rubbish\n\n1\t2\t3\n");
    CHECK(copy.entries().empty());
    for (int i = 0; i < 100; i++) {
        taste.Record(Track(("Bài số " + std::to_string(i)).c_str(), "Ai đó",
                           ("https://example.com/" + std::string(200, 'a')).c_str()),
                     100, now + 10 + i);
    }
    CHECK(taste.entries().size() <= MusicTaste::kMaxEntries &&
          taste.Save().size() <= MusicTaste::kMaxText);
    CHECK(taste.IsDisliked(Track("Hồng Nhan", "Jack")));  // Opinions outlive plays
    CHECK(taste.Last()->title == "Bài số 99");
    taste.Clear();
    CHECK(taste.Save().empty());
}

static void TestHls() {
    auto master = music::ParseHls("#EXTM3U\r\n#EXT-X-STREAM-INF:BANDWIDTH=1\r\nlist.m3u8\r\n",
                                  "https://a.vn/live/p.m3u8?x=/y");
    CHECK(master.variant == "https://a.vn/live/list.m3u8" && master.segments.empty());
    auto media = music::ParseHls(
        "#EXTM3U\n#EXT-X-MEDIA-SEQUENCE:42\n#EXTINF:10,\na.aac\n#EXTINF:10,\n/b.aac\n"
        "#EXTINF:10,\nhttps://c.vn/c.aac\n",
        "https://a.vn/live/list.m3u8");
    CHECK(media.sequence == 42 && media.variant.empty() && !media.ended &&
          media.segments.size() == 3);
    CHECK(media.segments[0] == "https://a.vn/live/a.aac" &&
          media.segments[1] == "https://a.vn/b.aac" && media.segments[2] == "https://c.vn/c.aac");
    CHECK(music::ParseHls("", "https://a.vn/").segments.empty());
}

static void TestArtists() {
    CHECK(music::SameArtist("Jack", "Jack, K-ICM") && music::SameArtist("J97", "Jack - J97"));
    CHECK(music::SameArtist("ICM", "Jack & K-ICM") &&
          music::SameArtist("Sơn Tùng", "Son Tung M-TP Official"));
    CHECK(!music::SameArtist("Jack", "Jack Johnson") && !music::SameArtist("", "") &&
          !music::SameArtist("Vũ", "Vũ Cát Tường"));
    CHECK(music::IsSongCredit("bài hát của Sơn Tùng M-TP") && !music::IsSongCredit("single") &&
          !music::IsSongCredit("làng của Việt Nam"));
    CHECK(music::CreditNames("đĩa đơn do rapper Jack sáng tác", "Jack") &&
          !music::CreditNames("bài hát của Sơn Tùng M-TP", "Toronono"));
    using Kind = music::Intent::Kind;
    CHECK(music::ParseIntent("Mở nhạc Jack").kind == Kind::kArtist);
    CHECK(music::ParseIntent("").kind == Kind::kNone &&
          music::ParseIntent("mở").kind == Kind::kNone);
    CHECK(music::ParseIntent("Tôi hay nghe nhạc lúc lái xe").kind != Kind::kFavorites);
    CHECK(music::ParseIntent("Tôi thích nghe bài Perfect, mở nha").kind != Kind::kFavorites);
    CHECK(music::Match({"Sóng Gió", ""}, "Sóng Gió", "Jack") >
          music::Match({"Sống Giỏ", ""}, "Sóng Gióo", "Jack"));
}

static void TestCommands() {
    using music::Command;
    CHECK(music::ParseCommand("Chuyển bài đi") == Command::kNext &&
          music::ParseCommand("Dừng nhạc") == Command::kStop);
    CHECK(music::ParseCommand("Tạm dừng một chút") == Command::kPause &&
          music::ParseCommand("Phát tiếp đi") == Command::kResume);
    CHECK(music::ParseCommand("Cho nhỏ lại") == Command::kQuieter &&
          music::ParseCommand("Mở to lên") == Command::kLouder);
    CHECK(music::ParseCommand("Đừng tắt nhạc") == Command::kNone &&
          music::ParseCommand("") == Command::kNone);
}

static void TestMemory() {
    using Result = UserMemory::Result;
    constexpr int64_t kDay = 86400, now = 20000 * kDay;
    UserMemory memory;
    CHECK(memory.Remember("", "món ăn yêu thích", "phở bò", true, 0, now) == Result::kSaved);
    CHECK(memory.Remember("mẹ", "món ăn yêu thích", "bún chả", true, 0, now + 1) == Result::kSaved);
    CHECK(memory.Remember("", "Món ăn yêu thích", "bún bò Huế", false, 0, now + 2) ==
          Result::kSaved);
    CHECK(memory.List(now + 3).size() == 2 && memory.List(now + 3)[0].text == "bún bò Huế" &&
          memory.List(now + 3)[0].confidence == 50);
    CHECK(memory.Remember("", "món ăn yêu thích", "bun bo hue", false, 0, now + 4) ==
          Result::kConfirmed);
    CHECK(memory.List(now + 5)[0].confidence == 60);
    CHECK(memory.Recall("mẹ tôi thích ăn món gì", now + 5)[0].text == "bún chả");
    CHECK(memory.Recall("xe máy", now + 5).empty());
    CHECK(memory.Remember("", "kỳ thi", "thi IELTS thứ bảy", true, 3, now) == Result::kSaved);
    CHECK(memory.Recall("ielts", now + kDay).size() == 1 &&
          memory.Recall("ielts", now + 4 * kDay).empty());
    for (const char* secret :
         {"mật khẩu là abc", "4111 1111 1111 1111", "mã OTP 123456", "079 123 456 789"}) {
        CHECK(memory.Remember("", "ghi chú", secret, true, 0, now) == Result::kSensitive);
    }
    CHECK(!UserMemory::IsSensitive("sinh năm 2004, học lớp 12, dậy lúc 06:30"));
    CHECK(memory.Remember("", " ", "x", true, 0, now) == Result::kEmpty);
    UserMemory copy;
    copy.Load(memory.Save());
    CHECK(copy.Save() == memory.Save() && copy.Forget(1) && !copy.Forget(1));
    for (int i = 0; i < 200; i++) {
        memory.Remember("", "chủ đề " + std::to_string(i), std::string(190, 'a') + "ệệệệ\t\n",
                        i % 2 == 0, 0, now + 10 + i);
        CHECK(memory.List(now + 10 + i)[0].topic == "chủ đề " + std::to_string(i));
    }
    CHECK(memory.Save().size() <= UserMemory::kMaxText &&
          memory.List(now + 300).size() <= UserMemory::kMaxEntries);
    copy.Load("rác\n1\t2\n\t\t\t\t\t\t\n");
    CHECK(copy.List(now).empty());
}

static void TestCare() {
    for (const char* danger :
         {"Tôi muốn tự tử", "TÔI MUỐN TỰ TỬ", "Mình không muốn sống nữa", "Em chỉ muốn chết thôi",
          "toi muon tu tu", "Mệt muốn chết, tôi muốn chết thật", "Tôi thấy chán sống rồi",
          "I want to die"}) {
        CHECK(care::SpeaksOfDanger(danger));
    }
    for (const char* fine : {"Từ từ thôi", "Tôi muốn từ từ học", "Buồn cười muốn chết",
                             "Đói muốn chết", "Chắn sóng", "Mở bài Sóng Gió", ""}) {
        CHECK(!care::SpeaksOfDanger(fine));
    }
    using care::Request;
    CHECK(care::ParseRequest("Hướng dẫn tôi tập thở đi") == Request::kBreathing);
    CHECK(care::ParseRequest("Cho tôi làm bài năm bốn ba hai một") == Request::kGrounding);
    CHECK(care::ParseRequest("Dừng bài tập thở") == Request::kStop &&
          care::ParseRequest("Tập thở là gì") == Request::kNone);
    CHECK(care::ParseRequest("Tôi thở không được") == Request::kNone &&
          care::IsHealthMatter("đang bị trầm cảm"));

    GuidedExercise exercise;
    CHECK(!exercise.active() && exercise.Tick().text.empty());
    exercise.Start(GuidedExercise::Kind::kBreathing, 1);
    int seconds = 0, cues = 0;
    std::string fifth;
    for (; exercise.active() && seconds < 1000; seconds++) {
        const auto step = exercise.Tick();
        cues += step.cue;
        if (seconds == 4)
            fifth = step.text;
        if (seconds == 9)
            CHECK(step.text == "Thở ra 1" && step.cue);
    }
    CHECK(fifth == "Hít vào 1" && seconds == 65 && cues == 13);
    exercise.Start(GuidedExercise::Kind::kGrounding, 0);
    for (seconds = 0; exercise.active() && seconds < 1000; seconds++)
        exercise.Tick();
    CHECK(seconds == 130);

    MoodJournal journal;
    CHECK(journal.Add(3, "x", 1) == 0 && journal.Save().empty());
    journal.Allow(true);
    CHECK(journal.Add(2, "thi\ttrượt", 100) == 1 && journal.Add(6, "", 100) == 0 &&
          journal.Add(4, "", 200) == 2);
    MoodJournal copy;
    copy.Load(journal.Save());
    CHECK(copy.allowed() && copy.Save() == journal.Save() && copy.entries()[0].note == "thi trượt");
    CHECK(copy.Edit(1, 3, "thi lại") && !copy.Edit(9, 3, "") && copy.Remove(1) &&
          copy.entries().size() == 1);
    for (int i = 0; i < 200; i++)
        journal.Add(3, std::string(300, 'b'), i);
    CHECK(journal.entries().size() <= MoodJournal::kMaxEntries &&
          journal.Save().size() <= MoodJournal::kMaxText);
    journal.Allow(false);
    CHECK(journal.entries().empty() && journal.Save().empty());
    CHECK(care::Guidance("stress").find("Nguồn") != std::string::npos &&
          care::Guidance("khác").find("Nguồn") == std::string::npos);
}

// A tiny pack: a 2x2 red body, shown as "neutral".
static std::vector<uint8_t> TinyPack() {
    std::vector<uint8_t> out = {'T', 'R', 'I', 'M', 'A', 'S', 'C', '1', 1, 0, 1, 0, 1, 0, 0, 0};
    const MascotPack::Sprite sprite = {16 + 16 + 20 + 14, 65, 2, 2, 1, 2};
    const MascotPack::Expression expression = {"neutral", 0, 1};
    const MascotPack::Layer layer = {0, 0xFFFF, 0xFFFF, 0, 0, 0, MascotPack::Role::kBody, 0};
    const auto add = [&](const void* data, size_t size) {
        out.insert(out.end(), static_cast<const uint8_t*>(data),
                   static_cast<const uint8_t*>(data) + size);
    };
    add(&sprite, sizeof(sprite));
    add(&expression, sizeof(expression));
    add(&layer, sizeof(layer));
    out.resize(out.size() + 64);
    out[out.size() - 60] = out[out.size() - 57] = 255;  // Colour 1: opaque red
    out.push_back(3 << 4 | 1);                          // Four pixels of it
    return out;
}

static void TestMascot() {
    using mascot::Tone;
    using State = MascotDirector::State;
    MascotPack pack;
    auto file = TinyPack();
    CHECK(pack.Load(file.data(), file.size()));
    std::vector<uint32_t> pixels(4);
    pack.Decode(0, pixels.data());
    CHECK(pixels == std::vector<uint32_t>(4, 0xFF0000FF));
    CHECK(std::string(pack.Find("laugh")->name) == "neutral");
    for (size_t size = 0; size < file.size(); size++) {
        CHECK(!pack.Load(file.data(), size));
    }
    // A damaged file is refused or drawn wrongly, but never read out of bounds.
    for (size_t at = 0; at < file.size(); at++) {
        for (int value : {0, 1, 0x7F, 0xFF}) {
            auto broken = file;
            broken[at] = value;
            MascotEngine engine(160, 128);
            if (engine.Load(broken.data(), broken.size())) {
                engine.Play(mascot::FindClip("idle_breathe"), 0);
                engine.Render({.now_ms = 500});
            }
        }
    }

    MascotEngine engine(160, 128);
    CHECK(engine.Load(file.data(), file.size()));
    engine.Play(mascot::FindClip("idle_look"), 0);
    const auto changed = engine.Render({.now_ms = 1000});
    CHECK(!changed.empty());
    engine.Commit(changed);
    CHECK(engine.Render({.now_ms = 1040}).empty());  // Nothing moved
    CHECK(engine.pixels()[0] == 0);

    CHECK(mascot::Clips().size() >= 100);
    std::set<std::string> names;
    for (const auto& clip : mascot::Clips()) {
        CHECK(names.insert(clip.name).second && clip.period_ms > 0 && clip.hold_ms > 0);
        const auto first = mascot::Sample(clip.motion, 0),
                   last = mascot::Sample(clip.motion, 0.9999f);
        CHECK(std::fabs(first.y - last.y) < 0.5f &&
              std::fabs(first.tilt - last.tilt) < 0.5f);  // Loops without a jump
    }

    // No joke reaches somebody who is sad, whatever is asked for.
    const char* emotions[] = {"neutral",   "happy",    "laughing",  "funny",       "sad",
                              "angry",     "crying",   "loving",    "embarrassed", "surprised",
                              "shocked",   "thinking", "winking",   "cool",        "relaxed",
                              "delicious", "kissy",    "confident", "sleepy",      "silly",
                              "confused",  "nonsense"};
    MascotDirector director;
    uint32_t now = 0;
    for (const char* emotion : emotions) {
        for (State state :
             {State::kIdle, State::kListening, State::kSpeaking, State::kConnecting}) {
            for (int i = 0; i < 40; i++) {
                now += 700;
                if (i == 20) {
                    director.Announce("laughing", now, 5000);
                }
                const auto* clip = director.Choose({.state = state,
                                                    .emotion = emotion,
                                                    .emotion_is_fresh = true,
                                                    .music = i > 30,
                                                    .beats_per_minute = 140,
                                                    .tender = true,
                                                    .humour = Humour::kFull},
                                                   now, i * 7919);
                CHECK(clip != nullptr && clip->tone == Tone::kGentle);
                clip = director.Choose({.state = state, .emotion = emotion, .humour = Humour::kOff},
                                       now, i);
                CHECK(clip->tone <= Tone::kNormal);
            }
        }
    }
    MascotDirector calm;
    CHECK(std::string(calm.Choose({.state = State::kSpeaking, .emotion = "happy"}, 0, 0)->cue) ==
          "happy");
    CHECK(std::string(calm.Choose({.music = true, .beats_per_minute = 100}, 10, 0)->cue) ==
          "music");
    calm.Announce("greet", 20, 1000);
    CHECK(std::string(calm.Choose({}, 30, 0)->cue) == "greet");
    CHECK(std::string(calm.Choose({}, 1100, 0)->cue) == "idle");

    CHECK(care::SoundsLow("Hôm nay tôi buồn quá") && care::SoundsLow("dạo này áp lực thi cử") &&
          care::SoundsLow("tôi muốn tự tử"));
    CHECK(!care::SoundsLow("buồn ngủ quá") && !care::SoundsLow("buồn cười thật") &&
          !care::SoundsLow("mở nhạc Sơn Tùng"));

    // A 1 kHz tone, then a drum at 120 beats per minute
    SoundMeter meter(24000);
    std::vector<int16_t> block(480);
    int at = 0;
    now = 1000;
    for (int i = 0; i < 20; i++, now += 20) {
        for (auto& sample : block) {
            sample =
                static_cast<int16_t>(12000 * std::sin(2 * std::numbers::pi * 1000 * at++ / 24000));
        }
        meter.Feed(block.data(), block.size(), now);
    }
    meter.Analyze(now);
    const auto* loudest = std::max_element(meter.bands(), meter.bands() + SoundMeter::kBands);
    CHECK(loudest - meter.bands() >= 9 && loudest - meter.bands() <= 11 && meter.loudness() > 0.9f);
    for (int i = 0; i < 400; i++, now += 20) {
        for (auto& sample : block) {
            const int in_beat = at % 12000;
            sample = static_cast<int16_t>(
                in_beat < 2400 ? 15000 * std::sin(2 * std::numbers::pi * 90 * in_beat / 24000) : 0);
            at++;
        }
        meter.Feed(block.data(), block.size(), now);
        meter.Analyze(now);
    }
    CHECK(meter.beats_per_minute() >= 112 && meter.beats_per_minute() <= 128);
    meter.Feed(block.data(), block.size(), now + 40);  // Newer than the moment of drawing
    meter.Analyze(now + 20);
    CHECK(meter.beats_per_minute() > 0);
    meter.Analyze(now + 1000);
    CHECK(meter.loudness() == 0 && meter.beats_per_minute() == 0);
}

// A speaker and a microphone that run from one clock, with late interrupts, lost blocks and pauses.
void TestEchoReference() {
    const auto sound = [](double seconds) {
        return 9000 * std::sin(2 * 3.14159265 * 440 * seconds) +
               5000 * std::sin(2 * 3.14159265 * 1730 * seconds);
    };
    constexpr int kMicBlock = 240, kPlayBlock = 240;
    EchoReference reference(kMicBlock);
    int64_t play_start = 1003700, mic_start = 1000000;
    int played = 0, recorded = 0, lost = 0;
    int64_t sample = 0;  // Of the microphone, as the reader sees it
    double worst = 0;
    int compared = 0, zeros = 0;
    std::vector<int32_t> block(kPlayBlock);
    std::vector<int16_t> out(160);
    for (int64_t now = 1000000; now < 5000000; now += 100) {
        const bool paused = now > 2500000 && now < 2900000;
        if (now >= play_start + (played + 1) * 10000LL) {
            if (!paused) {
                for (int i = 0; i < kPlayBlock; i++) {
                    block[i] = static_cast<int32_t>(
                                   sound((play_start + played * 10000LL) / 1e6 + i / 24000.0)) *
                               65536;
                }
                reference.OnPlayed(block.data(), kPlayBlock, now + played * 37 % 700);
            }
            played++;
        }
        if (now >= mic_start + (recorded + 1) * 15000LL) {
            reference.OnMicBlock(now + recorded * 53 % 600);
            recorded++;
            if (recorded == 100) {  // The reader was late; the oldest unread block is gone.
                reference.OnMicBlockLost();
                lost++;
            }
        }
        while (sample + 160 <= static_cast<int64_t>(recorded - lost) * kMicBlock &&
               reference.Ready(160)) {
            reference.Read(out.data(), 160);
            for (int i = 0; i < 160; i++, sample++) {
                const double at =
                    mic_start / 1e6 +
                    (sample + (sample >= 99 * kMicBlock ? lost * kMicBlock : 0)) / 16000.0;
                const bool steady = (at > 1.2 && at < 2.45) || at > 3.1;
                if (at > 2.55 && at < 2.88) {
                    zeros += out[i] == 0;
                } else if (steady) {
                    // Ahead by 2 ms, give or take the lateness of the interrupts
                    double best = 1e9;
                    for (int shift = 100; shift <= 300; shift++) {
                        best = std::min(best, std::fabs(out[i] - sound(at + shift / 100000.0)));
                    }
                    worst = std::max(worst, best);
                    compared++;
                }
            }
        }
    }
    CHECK(compared > 40000);
    CHECK(worst < 500);
    CHECK(zeros > 5000);
    CHECK(sample > 60000);

    // The distance to the played signal must not wander: the echo canceller would have to learn it
    // again.
    EchoReference steady(kMicBlock);
    std::vector<int32_t> ramp(kPlayBlock);
    int count = 0;
    int first = 0;
    bool moved = false;
    for (int ms = 0, mic = 0; ms < 1200; ms += 5) {
        if (ms % 10 == 0) {
            for (int i = 0; i < kPlayBlock; i++) {
                ramp[i] = (count++) * 65536;
            }
            steady.OnPlayed(ramp.data(), kPlayBlock, 1000000 + ms * 1000 + ms * 7 % 900);
        }
        if (ms % 15 == 0) {
            steady.OnMicBlock(1000000 + ms * 1000 + 2500 + ms * 11 % 900);
            mic++;
        }
        while (mic > 0 && (mic * kMicBlock) > 160 && steady.Ready(160) &&
               first + 160 <= mic * kMicBlock) {
            steady.Read(out.data(), 160);
            static int base = 0;
            const int offset = out[80] * 2 - (first + 80) * 3;
            if (first == 3200) {
                base = offset;
            } else if (first > 3200 && std::abs(offset - base) > 2) {
                moved = true;
            }
            first += 160;
        }
    }
    CHECK(first > 16000);
    CHECK(!moved);
}

static void TestMusicMenu() {
    std::vector<MusicTrack> library;
    for (const auto& [title, artist] : std::initializer_list<std::pair<const char*, const char*>>{
             {"Nắng Ấm Xa Dần", "Sơn Tùng M-TP"},
             {"Âm Thầm Bên Em", "Sơn Tùng M-TP"},
             {"Em Của Ngày Hôm Qua", "Sơn Tùng M-TP"},
             {"Bạc Phận", "Jack, K-ICM"},
             {"Sóng Gió", "Jack, K-ICM"},
             {"Sao Em Vô Tình", "Jack"},
             {"Buồn Của Anh", "Đạt G, K-ICM"},
             {"Ngày Mai Em Đi Mất", "Khải Đăng, Đạt G"},
             {"Kẻ Say Tình", "Quốc Thiên"},
             {"Kẻ Say Tình 2", "Quốc Thiên"}}) {
        MusicTrack track;
        track.title = title;
        track.artist = artist;
        library.push_back(track);
    }
    using Kind = music::Menu::Choice::Kind;
    music::Menu menu(library);
    // Four artists, the mix, ten songs. K-ICM and Khải Đăng are guests.
    CHECK(menu.items().size() == 15);
    CHECK(menu.items()[2].label != "K-ICM" && menu.items()[3].label != "K-ICM");
    CHECK(menu.items()[4].label == "Trộn tất cả");
    CHECK(menu.pages() == 3);
    CHECK(menu.Rows().size() == 5 && menu.Rows()[0].first == "1");

    const auto plays = [&](const char* speech) {
        const auto choice = menu.Choose(speech);
        return choice.kind == Kind::kPlay && choice.groups.size() == 1 &&
                       choice.groups[0].size() == 1
                   ? library[choice.groups[0][0]].title
                   : std::string();
    };
    const auto groups = [&](const char* speech) {
        const auto choice = menu.Choose(speech);
        return choice.kind == Kind::kPlay ? static_cast<int>(choice.groups.size()) : 0;
    };
    CHECK(plays("Số 6") == menu.items()[5].label);
    CHECK(plays("Bài số sáu.") == menu.items()[5].label);
    CHECK(plays("Mười hai") == menu.items()[11].label);
    CHECK(plays("Chọn bài mười lăm đi") == menu.items()[14].label);
    CHECK(plays("Sóng Gió") == "Sóng Gió");
    CHECK(plays("Bài Nắng Ấm Xa Dần đi") == "Nắng Ấm Xa Dần");
    CHECK(plays("Em của ngày hôm qua") == "Em Của Ngày Hôm Qua");
    CHECK(plays("Kẻ Say Tình 2") == "Kẻ Say Tình 2");
    CHECK(plays("Kẻ Say Tình") == "Kẻ Say Tình");
    CHECK(menu.Choose("Jack").groups.at(0).size() == 3);
    CHECK(groups("Số 1") == 1);
    CHECK(groups("Mix 1 với 2") == 2);
    CHECK(groups("số một và số ba") == 2);
    CHECK(groups("Số 5") == 4);
    CHECK(groups("Trộn tất cả") == 4);
    CHECK(groups("Mix Jack với Sơn Tùng") == 2);
    CHECK(groups("Số 40") == 0);
    CHECK(groups("Hôm nay trời đẹp quá") == 0);
    CHECK(groups("Năm nay bạn mấy tuổi") == 0);
    CHECK(groups("Sóng Gió là ai hát") == 0);
    CHECK(menu.Choose("Thôi").kind == Kind::kClose);

    CHECK(menu.Choose("Trang sau").kind == Kind::kPage && menu.page() == 1);
    CHECK(menu.Rows()[0].first == "6");
    CHECK(menu.Choose("Trang ba").kind == Kind::kPage && menu.page() == 2);
    CHECK(menu.Choose("Xem tiếp").kind == Kind::kPage && menu.page() == 0);
    CHECK(menu.Choose("Chân sâu").kind == Kind::kPage && menu.page() == 1);
    CHECK(menu.Choose("Trang một").kind == Kind::kPage && menu.page() == 0);
    CHECK(plays("Số sáu") == menu.items()[5].label);
    CHECK(menu.Choose("Trang trước").kind == Kind::kPage && menu.page() == 2);

    menu.Rewind();
    CHECK(menu.MarkedRow() == -1 && menu.ChooseMarked().kind == Kind::kNone);
    menu.MarkNext();
    CHECK(menu.MarkedRow() == 0 && menu.ChooseMarked().groups.size() == 1);
    for (int i = 0; i < 5; i++) {
        menu.MarkNext();
    }
    CHECK(menu.page() == 1 && menu.MarkedRow() == 0);
    CHECK(library[menu.ChooseMarked().groups.at(0).at(0)].title == menu.items()[5].label);
    for (int i = 0; i < 10; i++) {
        menu.MarkNext();
    }
    CHECK(menu.page() == 0 && menu.MarkedRow() == 0);

    CHECK(menu.Mix("Mix Jack với Sơn Tùng MTV").groups.size() == 2);
    CHECK(menu.Mix("Mở nhạc của Đạt G và Quốc Thiên").groups.size() == 2);
    CHECK(menu.Mix("Trộn nhạc Jack, Sơn Tùng với Đạt G được không").groups.size() == 3);
    CHECK(menu.Mix("Mix nhạc đi").groups.size() == 4);
    CHECK(menu.Mix("Mix Jack với Mỹ Tâm").kind == Kind::kNone);
    CHECK(menu.Mix("Jack với Sơn Tùng ai hát hay hơn").kind == Kind::kNone);
    CHECK(menu.Mix("Đừng mix Jack với Sơn Tùng").kind == Kind::kNone);
    CHECK(menu.Mix("Mở nhạc Jack").kind == Kind::kNone);
    CHECK((music::Menu::Interleave({{0, 1, 2}, {3}, {4, 5}}) ==
           std::vector<size_t>{0, 3, 4, 1, 5, 2}));

    for (const char* speech : {"Tôi muốn nghe nhạc", "Mở nhạc đi", "Có những bài gì",
                               "Cho tôi xem danh sách bài hát", "Gợi ý nhạc cho tôi"}) {
        CHECK(music::WantsMenu(speech));
    }
    for (const char* speech :
         {"Mở nhạc Jack", "Mở bài Sóng Gió", "Tôi không muốn nghe nhạc", "Tắt nhạc",
          "Tự chọn nhạc đi", "Danh sách nhắc nhở", "Mở những bài tôi thích", "Mở nhạc buồn",
          "Bạn khỏe không", "Mở đài"}) {
        CHECK(!music::WantsMenu(speech));
    }

    music::Menu empty({});
    CHECK(empty.items().empty() && empty.Rows().empty());
}

int main() {
    TestMusicMenu();
    TestTaste();
    TestHls();
    TestArtists();
    TestCommands();
    TestMemory();
    TestCare();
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
    for (const char* speech : {"Mở bài Cao Ốc 20", "Mở bài Cao Ốc hai mươi"}) {
        CHECK(music::FindRequest(speech, "Cao Ốc 20") > 0);
    }
    CHECK(music::FindRequest("Mở bài Là một thằng con trai", "Là 1 Thằng Con Trai") > 0);
    CHECK(music::FindRequest("Mở bài Kẻ Say Tình ba", "Kẻ Say Tình 3") > 0);
    CHECK(music::FindRequest("Mở bài Kẻ Say Tình ba", "Kẻ Say Tình 2") < 0);
    // Speech recognition wrote these for the real names.
    CHECK(music::Match({"", "Sơn Tùng MTV"}, "Nắng Ấm Xa Dần", "Sơn Tùng M-TP") > 0);
    CHECK(music::Match({"", "Song Tùng"}, "Nắng Ấm Xa Dần", "Sơn Tùng M-TP") > 0);
    CHECK(music::Match({"", "Đạt Ghi"}, "Buồn Của Anh", "Đạt G, K-ICM") == 0);
    CHECK(music::Match({"", "Đạt G"}, "Ngày Mai Em Đi Mất", "Khải Đăng, Đạt G") > 0);
    CHECK(music::Match({"Kẻ Say Tình 2", ""}, "Kẻ Say Tình 2", "Quốc Thiên") >
          music::Match({"Kẻ Say Tình 2", ""}, "Kẻ Say Tình", "Quốc Thiên"));
    CHECK(music::Match({"Kẻ Say Tình", ""}, "Kẻ Say Tình", "Quốc Thiên") >
          music::Match({"Kẻ Say Tình", ""}, "Kẻ Say Tình 2", "Quốc Thiên"));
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
    CHECK(bond.GetMood(noon) == Bond::Mood::kCalm);
    CHECK(bond.GetMood(noon + 5 * 3600) == Bond::Mood::kCalm);
    CHECK(bond.GetMood(noon + 11 * 3600) == Bond::Mood::kSleepy);
    int levels = 0;
    for (int i = 0; i < 100; i++) {
        levels += bond.OnTalk(noon);
    }
    CHECK(levels == 1 && bond.state().points == 40 && bond.level() == 1);
    CHECK(bond.GetMood(noon + 60) == Bond::Mood::kHappy);
    bond.OnTalk(noon + kDay);
    CHECK(bond.DaysTogether(noon + kDay) == 2);
    bond.OnTalk(noon + 5 * kDay);
    CHECK(bond.DaysTogether(noon + 5 * kDay) == 6);

    TestMascot();
    TestEchoReference();
    TestDamagedInput();

    printf("%d failures\n", failures);
    return failures;
}
