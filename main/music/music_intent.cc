#include "music_intent.h"

#include <algorithm>
#include <initializer_list>
#include <sstream>
#include <vector>

#include "music_match.h"

namespace music {
namespace {

// The sentence as folded words that remember which spoken token they came from.
class Sentence {
public:
    explicit Sentence(const std::string& speech) {
        std::istringstream stream(speech);
        for (std::string token; stream >> token;) {
            std::istringstream folded(Fold(token));
            for (std::string word; folded >> word;) {
                words_.push_back(word);
                origin_.push_back(tokens_.size());
            }
            tokens_.push_back(token);
        }
        end_ = words_.size();
    }

    bool empty() const { return begin_ >= end_; }
    size_t size() const { return empty() ? 0 : end_ - begin_; }
    const std::string& operator[](size_t i) const { return words_[begin_ + i]; }

    bool StartsWith(const std::string& phrase, size_t at = 0) const {
        const auto wanted = Split(phrase);
        if (at + wanted.size() > size()) {
            return false;
        }
        for (size_t i = 0; i < wanted.size(); i++) {
            if ((*this)[at + i] != wanted[i]) {
                return false;
            }
        }
        return true;
    }
    int Find(const std::string& phrase) const {
        for (size_t i = 0; i < size(); i++) {
            if (StartsWith(phrase, i)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
    int FindLast(const std::string& phrase) const {
        for (size_t i = size(); i-- > 0;) {
            if (StartsWith(phrase, i)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
    bool Has(std::initializer_list<const char*> phrases) const {
        return std::any_of(phrases.begin(), phrases.end(),
                           [&](const char* p) { return Find(p) >= 0; });
    }
    // Repeatedly drops any of the phrases from the front or back. Returns true when any was
    // dropped.
    bool TrimFront(std::initializer_list<const char*> phrases) {
        bool any = false;
        for (bool again = true; again;) {
            again = false;
            for (const char* phrase : phrases) {
                if (StartsWith(phrase)) {
                    begin_ += Split(phrase).size();
                    again = any = true;
                }
            }
        }
        return any;
    }
    void TrimBack(std::initializer_list<const char*> phrases) {
        for (bool again = true; again;) {
            again = false;
            for (const char* phrase : phrases) {
                const size_t count = Split(phrase).size();
                if (size() > count && StartsWith(phrase, size() - count)) {
                    end_ -= count;
                    again = true;
                }
            }
        }
    }
    Sentence Sub(size_t from, size_t count = SIZE_MAX) const {
        Sentence part = *this;
        part.begin_ = begin_ + std::min(from, size());
        part.end_ = part.begin_ + std::min(count, end_ - part.begin_);
        return part;
    }
    // The words as spoken, without punctuation at the ends.
    std::string Text() const {
        std::string text;
        size_t last = SIZE_MAX;
        for (size_t i = begin_; i < end_; i++) {
            if (origin_[i] != last) {
                last = origin_[i];
                text += (text.empty() ? "" : " ") + tokens_[last];
            }
        }
        const char* kPunctuation = " .,!?;:\"'";
        const size_t first = text.find_first_not_of(kPunctuation);
        return first == std::string::npos
                   ? ""
                   : text.substr(first, text.find_last_not_of(kPunctuation) - first + 1);
    }

private:
    static std::vector<std::string> Split(const std::string& phrase) {
        std::istringstream stream(phrase);
        std::vector<std::string> words;
        for (std::string word; stream >> word;) {
            words.push_back(word);
        }
        return words;
    }

    std::vector<std::string> tokens_, words_;
    std::vector<size_t> origin_;
    size_t begin_ = 0, end_ = 0;
};

const char* FindMood(const Sentence& s) {
    static const struct {
        const char* phrase;
        const char* mood;
    } kMoods[] = {
        {"hoc bai", "focus"},      {"de hoc", "focus"},     {"lam viec", "focus"},
        {"tap trung", "focus"},    {"doc sach", "focus"},   {"de ngu", "sleep"},
        {"di ngu", "sleep"},       {"ngu ngon", "sleep"},   {"ru ngu", "sleep"},
        {"de ngu", "sleep"},       {"gym", "workout"},      {"the duc", "workout"},
        {"chay bo", "workout"},    {"the thao", "workout"}, {"vui", "happy"},
        {"soi dong", "happy"},     {"buon", "sad"},         {"tam trang", "sad"},
        {"thu gian", "relax"},     {"nhe nhang", "relax"},  {"chill", "relax"},
        {"lofi", "relax"},         {"lo fi", "relax"},      {"em diu", "relax"},
        {"chuan bi ngu", "sleep"}, {"mat ngu", "sleep"},    {"nhac nhe", "relax"},
        {"quay", "happy"},         {"khong loi", "relax"},  {"bai tap", "focus"},
        {"on thi", "focus"},       {"deadline", "focus"},   {"kho ngu", "sleep"},
        {"be ngu", "sleep"},       {"tap ta", "workout"},   {"hit dat", "workout"},
        {"sung len", "workout"},   {"that tinh", "sad"},    {"suy di", "sad"},
        {"em em", "relax"},        {"ca phe", "relax"},     {"em dem", "relax"},
        {"sap ngu", "sleep"},      {"bi ngu", "sleep"},     {"tap ta", "workout"},
        {"tiec", "happy"},
    };
    for (const auto& [phrase, mood] : kMoods) {
        if (s.Find(phrase) >= 0) {
            return mood;
        }
    }
    return nullptr;
}

// "Chúng Ta Của Hiện Tại": what follows "của" is part of the title, not a singer.
bool IsNoArtist(Sentence s) {
    s.TrimBack({"remix", "cover", "karaoke", "acoustic", "live", "ban", "piano", "beat", "lofi"});
    static const char* kWords[] = {"hien tai", "tuong lai", "qua khu", "anh",        "em",
                                   "toi",      "minh",      "gio",     "ngay xua",   "nguoi ta",
                                   "chung ta", "ngay mai",  "hom qua", "rieng anh",  "rieng em",
                                   "me",       "cha",       "ba",      "nguoi khac", "ai",
                                   "bien",     "mua"};
    return std::any_of(std::begin(kWords), std::end(kWords),
                       [&](const char* w) { return s.StartsWith(w) && Fold(s.Text()) == w; });
}

std::string ArtistText(Sentence s) {
    s.TrimFront({"cua", "do", "ca si", "nghe si", "rapper", "nhom", "ban nhac"});
    // "anh Jack", but not the singer named only "Anh"
    if (s.size() > 1) {
        s.TrimFront({"anh", "chi", "chu", "co"});
    }
    s.TrimBack({"hat", "trinh bay"});
    return s.Text();
}

}  // namespace

Intent ParseIntent(const std::string& speech) {
    using Kind = Intent::Kind;
    Intent intent;
    Sentence s(speech);
    const auto is = [&](Kind kind) {
        intent.kind = kind;
        return intent;
    };

    if (s.Has({"xoa lich su nghe", "xoa lich su nhac", "xoa so thich", "quen so thich"})) {
        return is(Kind::kForget);
    }
    const bool this_song = s.Has({"bai nay", "bai hat nay", "bai vua roi", "bai do"});
    if (this_song &&
        s.Has({"khong thich", "ko thich", "ghet", "chan", "dung mo bai nay", "khong hay", "do qua",
               "te qua", "dung phat bai nay", "dung bat bai nay", "do ec", "khoi mo bai nay",
               "te that", "bo bai nay ra"})) {
        return is(Kind::kDislike);
    }
    if (this_song &&
        s.Has({"thich", "yeu bai", "hay qua", "me bai", "hay ghe", "hay that", "dinh qua",
               "dinh that", "ung bai", "hay lam"}) &&
        !s.Has({"khong", "giong", "tuong tu"})) {
        return is(Kind::kLike);
    }

    static const std::vector<std::string> kVerbs = {"mo",   "phat", "bat",  "nghe", "choi",
                                                    "play", "tim",  "chon", "kiem", "hat"};
    static const std::vector<std::string> kRefusals = {"dung", "tat", "khong", "ngung", "ko"};
    const auto one_of = [](const std::vector<std::string>& list, const std::string& word) {
        return std::find(list.begin(), list.end(), word) != list.end();
    };
    s.TrimBack({"duoc khong", "duoc ko", "duoc khong ban", "duoc chu"});
    if (s.Has({"la ai", "la gi", "cua ai", "ai hat", "ai la", "bao gio", "bai nay ten", "may tuoi",
               "tai sao", "nghe chua", "sang tac", "hay khong", "co hay"}) ||
        (s.Has({"bat den",    "mo den",    "tat den",     "quat",         "dieu hoa",
                "am luong",   "loa len",   "bao thuc",    "nho len",      "to len",
                "man hinh",   "mo cua ra", "mo cua so",   "mo mieng",     "mo app",
                "mo to",      "may lanh",  "mo ti vi",    "mo may lanh",  "mo may tinh",
                "mo may bay", "mo mat",    "nghe noi la", "nghe noi mai", "nghe noi hom",
                "nghe tin",   "vua di",    "moi di"}) &&
         !s.Has({"mo nhac", "mo bai", "nghe bai", "phat bai", "phat nhac"}))) {
        return intent;
    }
    if (s.size() > 1 && s[s.size() - 1] == "chua") {
        return intent;  // "Bạn nghe bài này chưa"
    }
    // Telling a story: "hôm qua tôi nghe bài ...", "tôi mở bài ... rồi mà"
    if (s.StartsWith("hom qua toi") || s.StartsWith("hom qua minh") ||
        s.Has({"roi ma", "roi do"})) {
        return intent;
    }
    // Asking whether the robot can or has: "có nhạc Mỹ Tâm không", "bạn có thể mở bài ... không"
    if (s.Has({"co the mo", "co the phat", "co the bat", "co bai", "co nhac"}) ||
        s.StartsWith("co")) {
        for (int at; (at = s.FindLast("khong")) > 0 && at + 4 >= static_cast<int>(s.size());) {
            s = s.Sub(0, at);
        }
    }
    const int has = s.StartsWith("co bai") || s.StartsWith("co nhac") ? 0 : -1;
    size_t verb = 0;
    // "Bài Hồng Nhan đi bạn"
    if (s.StartsWith("bai") && s.size() > 2 && !s.Has({"bai nay", "bai do"})) {
        Sentence request = s;
        request.TrimBack({"ban", "tribot", "nha", "nhe"});
        if (request.size() > 2 && request[request.size() - 1] == "di") {
            intent.song = request.Sub(1, request.size() - 2).Text();
            return is(Kind::kSong);
        }
    }
    if (s.StartsWith("chuyen sang") || s.StartsWith("chuyen qua") || s.StartsWith("doi sang") ||
        s.StartsWith("doi qua")) {
        s = s.Sub(1);
        verb = s.size();
        intent.kind = Kind::kSong;  // Decided below
    }
    while (has < 0 && verb < s.size() && verb < 7 && !one_of(kVerbs, s[verb])) {
        if (one_of(kRefusals, s[verb])) {
            return intent;
        }
        verb++;
    }
    const Sentence whole = s;
    if (has == 0) {
        s = s.Sub(1);
    } else if (verb < s.size() && verb < 7) {
        s = s.Sub(verb);
    } else if (intent.kind == Kind::kNone && !s.Has({"moi nhat"}) &&
               !(s.StartsWith("nhac") && s.size() > 1)) {
        return intent;
    }
    intent.kind = Kind::kNone;
    s.TrimFront({"mo",   "phat", "bat",     "nghe",     "choi",   "play",      "tim", "chon",
                 "kiem", "hat",  "chuyen",  "qua",      "sang",   "cho",       "toi", "minh",
                 "tui",  "giup", "dum",     "gium",     "ho cai", "chung toi", "len", "di",
                 "lai",  "thu",  "em nghe", "anh nghe", "xem",    "nao",       "ho"});
    s.TrimBack({"di",           "nhe",          "nha",          "nhen",          "a",
                "voi",          "lien",         "ngay",         "cho toi",       "cho minh",
                "cho tui",      "cho toi nghe", "ban",          "ban nhe",       "mo len",
                "mo di",        "mo",           "phat",         "nghe thu",      "thu",
                "trong khi",    "giup toi",     "giup minh",    "giup tui",      "nao",
                "coi",          "xem",          "cho toi nghe", "cho minh nghe", "nghe",
                "tribot",       "tribot oi",    "ban oi",       "bay gio",       "duoc khong",
                "ngay lap tuc", "ngay bay gio", "len",          "cai",           "choi"});

    // "giúp anh bài ...", "giùm con bài ..."
    for (const char* self : {"anh", "chi", "em", "con", "chau", "me", "bac", "ong", "ba"}) {
        if (s.StartsWith(std::string(self) + " bai")) {
            s = s.Sub(1);
        }
    }
    s.TrimBack({"ghe", "cai coi", "voi a", "len nghe cho vui", "nghe cho vui", "cho vui",
                "mo len nghe", "di", "thi"});
    if (whole.Has({"them nghe", "muon nghe"})) {
        s.TrimBack({"qua"});
    }

    // "Tôi thích nghe bài Hồng Nhan" names one song, not the favourites.
    const int one = std::max(whole.Find("thich nghe bai"), whole.Find("thich bai"));
    if (!(one >= 0 && whole.Find("nhung bai") < 0) &&
        whole.Has({"toi thich", "minh thich", "yeu thich", "em thich", "anh thich", "tui thich",
                   "ua thich", "ma toi hay nghe", "ma minh hay nghe", "bai ruot", "nhac ruot"}) &&
        whole.Has({"nhac", "bai", "nhung bai", "danh sach", "bai hat", "playlist"}) &&
        (s.Find("cua") < 0 || s.Has({"cua toi", "cua minh", "cua tui"}))) {
        return is(Kind::kFavorites);
    }
    if (whole.Has({"hom qua"}) &&
        whole.Has({"bai hom qua", "nhac hom qua", "bai hat hom qua", "nghe hom qua", "toi hom qua",
                   "dem hom qua", "hom qua toi", "hom qua minh", "hom qua hay", "hom qua nghe",
                   "hom qua da"})) {
        return is(Kind::kYesterday);
    }
    if (whole.Has({"cung ca si", "ca si nay", "ca si do", "cung nghe si"})) {
        return is(Kind::kSameArtist);
    }
    if (whole.Has({"luc nay", "vua roi", "vua nay", "ban nay", "vua nghe", "nghe lai bai nay",
                   "bai truoc", "hoi nay", "khi nay"}) &&
        !whole.Has({"tuong tu", "giong"})) {
        return is(Kind::kLast);
    }
    if (whole.Has({"thinh hanh", "xu huong", "trending", "dang hot", "nhac hot", "gi hot",
                   "dang noi", "nhieu nguoi nghe", "viral", "bang xep hang", "top nhac",
                   "hot nhat"})) {
        return is(Kind::kTrending);
    }
    if (whole.Has({"tu chon", "bat ky", "bat ki", "gi cung duoc", "ngau nhien", "nao cung duoc",
                   "tuy ban", "tuy y", "chon dai", "gi do", "bat dai bai", "mo dai bai",
                   "phat dai bai"})) {
        intent.any = true;
        return is(Kind::kSurprise);
    }
    if (s.StartsWith("dai") || s.StartsWith("kenh") ||
        whole.Has({"radio", "vov", "vov3", "ra di o"})) {
        return is(Kind::kRadio);
    }

    if (int newest = whole.Find("moi nhat"); newest >= 0 || s.StartsWith("bai moi cua")) {
        Sentence artist = newest >= 0 ? whole.Sub(newest + 2) : s.Sub(2);
        if (const int rest = artist.Find("la bai"); rest > 0) {
            artist = artist.Sub(0, rest);
        }
        artist.TrimBack({"di", "nhe", "nha", "nghe thu", "mo", "nghe", "voi", "thu", "len"});
        if (Fold(artist.Text()) == "di" || Fold(artist.Text()) == "nghe thu" ||
            Fold(artist.Text()) == "mo") {
            artist = artist.Sub(artist.size());
        }
        if (artist.empty()) {
            artist = whole.Sub(0, std::max(newest, 0));
            if (const int owns = artist.Find("co bai"); owns > 0) {
                artist = artist.Sub(0, owns);
            }
            artist.TrimFront({"mo", "phat", "bat", "nghe", "cho", "toi", "nhung", "cac", "bai",
                              "hat", "nhac", "ca khuc"});
        }
        intent.artist = ArtistText(artist);
        return intent.artist.empty() ? is(Kind::kTrending) : is(Kind::kNewest);
    }

    // What is asked for: "nhạc ..." names a kind of music or a singer, "bài ..." names a song.
    const bool plural =
        s.TrimFront({"nhung", "cac", "may", "vai", "mot vai", "mot so", "danh sach", "tat ca",
                     "toan bo", "playlist", "album", "list nhac", "tuyen tap", "it"});
    if (s.TrimFront({"mot"}) && s.empty()) {
        return intent;
    }
    const bool music = s.StartsWith("nhac");
    if (const int bai = s.Find("bai"); bai > 0 && bai <= 2 && !music && s.StartsWith("minh")) {
        s = s.Sub(bai);
    }
    const bool titled = s.TrimFront({"bai hat", "ca khuc", "bai nhac", "bai", "track"});
    if (music || (titled && s.StartsWith("nhac")) ||
        (titled && FindMood(s) && s.StartsWith("nao"))) {
        const char* mood = FindMood(s) != nullptr ? FindMood(whole) : nullptr;
        s.TrimFront({"nhac"});
        if (s.empty()) {
            // "Tôi đang học bài, mở nhạc đi"
            if (const char* around = FindMood(whole); around != nullptr) {
                intent.mood = around;
                return is(Kind::kMood);
            }
            return is(Kind::kSurprise);
        }
        if (Fold(s.Text()) == "viet" || Fold(s.Text()) == "viet nam" || Fold(s.Text()) == "tre") {
            return is(Kind::kRadio);
        }
        if (mood != nullptr && s.Find("cua") < 0) {
            intent.mood = mood;
            return is(Kind::kMood);
        }
        // "nhạc bài Hồng Nhan"
        if (!s.StartsWith("bai")) {
            intent.artist = ArtistText(s);
            return is(Kind::kArtist);
        }
        s.TrimFront({"bai hat", "bai"});
    }
    if (s.StartsWith("ban") && s.size() > 2) {
        const Sentence version = s.Sub(1);
        for (const char* kind :
             {"cover", "remix", "karaoke", "acoustic", "piano", "live", "lofi"}) {
            if (version.StartsWith(kind)) {
                s = version;
                break;
            }
        }
    }
    if (s.empty()) {
        return titled ? is(Kind::kSurprise) : intent;
    }
    if (titled &&
        (s.StartsWith("nao do cua") || s.StartsWith("gi do cua") || s.StartsWith("nao cua"))) {
        s = s.Sub(s.Find("cua"));
    }
    if (s.StartsWith("cua") || (plural && titled)) {
        intent.artist = ArtistText(s);
        return is(Kind::kArtist);
    }
    if (s.StartsWith("ca si") || (!titled && IsKnownArtist(s.Text()))) {
        intent.artist = ArtistText(s);
        return is(Kind::kArtist);
    }

    for (const char* separator : {"cua", "do", "ca si"}) {
        const int at = s.FindLast(separator);
        if (at > 0) {
            Sentence right = s.Sub(at + (separator[1] == 'a' && separator[2] == ' ' ? 0 : 1));
            if (!right.empty() && !IsNoArtist(right)) {
                intent.song = s.Sub(0, at).Text();
                intent.artist = ArtistText(right);
                return is(Kind::kSong);
            }
        }
    }
    // "Hồng Nhan Jack": a well-known singer named last
    for (size_t at = 1; at < s.size(); at++) {
        if (IsKnownArtist(s.Sub(at).Text())) {
            intent.song = s.Sub(0, at).Text();
            intent.artist = s.Sub(at).Text();
            return is(Kind::kSong);
        }
    }
    intent.song = s.Text();
    return is(Kind::kSong);
}

Command ParseCommand(const std::string& speech) {
    const Sentence s(speech);
    if (s.empty() || s.size() > 12 ||
        s.Has({"dung chuyen", "dung tat", "dung dung", "khong dung", "khong tat", "dung giam",
               "dung tang", "la gi", "tai sao", "bao thuc", "den", "quat", "tuoi", "hoc"})) {
        return Command::kNone;
    }
    if (s.Has({"am luong len", "tang am luong", "tang volume", "volume len", "to chut", "van to",
               "lon chut", "tang tieng", "to len", "lon len", "to hon", "lon hon", "to tieng len",
               "mo to"})) {
        return Command::kLouder;
    }
    if (s.Has({"giam am luong", "am luong xuong", "giam bot am luong", "giam volume", "be xuong",
               "bot to", "nho chut", "nho di", "nho lai", "nho xuong", "nho hon chut", "nho hon di",
               "be lai", "nho tieng", "nho bot", "van nho", "giam tieng"})) {
        return Command::kQuieter;
    }
    if (s.Has({"tam dung", "tam ngung", "ngung mot chut", "dung mot chut", "dung mot lat",
               "dung nhac mot", "tam nghi", "ngung xiu", "dung xiu", "dung chut", "cho xiu",
               "pause"})) {
        return Command::kPause;
    }
    if (s.Has({"tiep tuc", "phat tiep", "mo tiep", "hat tiep", "nghe tiep", "choi tiep",
               "chay tiep", "lai tiep"})) {
        return Command::kResume;
    }
    if (s.Has({"bai truoc", "quay lai bai", "lui bai", "lui lai"})) {
        return Command::kPrevious;
    }
    if (s.Has({"chuyen bai", "bai tiep", "bai khac", "bai ke", "qua bai", "doi bai", "bo qua",
               "next", "bai sau", "skip", "bai moi di", "bo bai nay"})) {
        return Command::kNext;
    }
    if (s.Has({"dung nhac", "tat nhac", "dung bai", "tat bai", "dung lai", "dung phat",
               "ngung phat", "ngung nhac", "tat di", "dung hat", "khong nghe nua", "tat radio",
               "tat dai", "dung mo nhac", "im di", "stop", "nghi nghe", "cai nhac", "khoi nghe"})) {
        return Command::kStop;
    }
    return Command::kNone;
}

}  // namespace music
