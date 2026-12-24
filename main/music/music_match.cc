#include "music_match.h"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <vector>

namespace music {
namespace {

// Base letter for the Latin characters used in Vietnamese; 0 = combining mark, ' ' = separator.
char BaseLetter(uint32_t c) {
    if (c < 0x80) {
        if (c >= 'A' && c <= 'Z')
            return static_cast<char>(c + 32);
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? static_cast<char>(c) : ' ';
    }
    if (c >= 0x300 && c <= 0x36F)
        return 0;
    if (c >= 0x1EA0 && c <= 0x1EF9) {
        return c <= 0x1EB7   ? 'a'
               : c <= 0x1EC7 ? 'e'
               : c <= 0x1ECB ? 'i'
               : c <= 0x1EE3 ? 'o'
               : c <= 0x1EF1 ? 'u'
                             : 'y';
    }
    switch (c) {
        case 0x102:
        case 0x103:
            return 'a';
        case 0x110:
        case 0x111:
            return 'd';
        case 0x128:
        case 0x129:
            return 'i';
        case 0x168:
        case 0x169:
        case 0x1AF:
        case 0x1B0:
            return 'u';
        case 0x1A0:
        case 0x1A1:
            return 'o';
    }
    if (c >= 0xC0 && c <= 0xFF) {
        static const char kLatin1[] = "aaaaaaaceeeeiiiidnooooo ouuuuy s";
        return kLatin1[(c - 0xC0) % 32];
    }
    return ' ';
}

std::vector<std::string> Words(const std::string& folded) {
    std::vector<std::string> words;
    std::istringstream stream(folded);
    for (std::string word; stream >> word;) {
        words.push_back(word);
    }
    return words;
}

// Speech recognition writes the number in a title either way: "Cao Ốc 20", "Cao Ốc hai mươi".
std::string SpellNumbers(const std::string& folded) {
    static const char* const kNumbers[] = {"khong", "mot", "hai", "ba",   "bon", "nam",
                                           "sau",   "bay", "tam", "chin", "muoi"};
    std::string spelled;
    for (std::string word : Words(folded)) {
        if (word == "20") {
            word = "hai muoi";
        } else if (word == "10" || (word.size() == 1 && word[0] >= '0' && word[0] <= '9')) {
            word = kNumbers[word == "10" ? 10 : word[0] - '0'];
        }
        spelled += (spelled.empty() ? "" : " ") + word;
    }
    return spelled;
}

bool Contains(const std::vector<std::string>& words, const std::string& word) {
    return std::find(words.begin(), words.end(), word) != words.end();
}

bool ContainsAll(const std::vector<std::string>& words, const std::vector<std::string>& wanted) {
    return std::all_of(wanted.begin(), wanted.end(),
                       [&](const std::string& word) { return Contains(words, word); });
}

bool OneLetterApart(const std::string& a, const std::string& b) {
    const std::string& longer = a.size() >= b.size() ? a : b;
    const std::string& shorter = a.size() >= b.size() ? b : a;
    if (shorter.size() < 3 || longer.size() - shorter.size() > 1) {
        return false;
    }
    size_t i = 0;
    while (i < shorter.size() && shorter[i] == longer[i]) {
        i++;
    }
    return shorter.substr(longer.size() == shorter.size() ? i + 1 : i) == longer.substr(i + 1);
}

std::vector<std::string> ArtistWords(const std::string& name) {
    static const std::vector<std::string> kNoise = {"official", "music", "channel",
                                                    "vn",       "ca",    "si"};
    auto all = Words(Fold(name));
    std::vector<std::string> words;
    for (const auto& word : all) {
        if (!Contains(kNoise, word)) {
            words.push_back(word);
        }
    }
    return words.empty() ? all : words;
}

}  // namespace

std::string Fold(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size();) {
        const uint8_t lead = text[i];
        const int length = lead < 0x80    ? 1
                           : lead >= 0xF0 ? 4
                           : lead >= 0xE0 ? 3
                           : lead >= 0xC0 ? 2
                                          : 1;
        uint32_t c = length == 1 ? lead : lead & (0xFF >> (length + 1));
        for (int k = 1; k < length && i + k < text.size(); k++) {
            c = (c << 6) | (text[i + k] & 0x3F);
        }
        i += length;
        const char base = BaseLetter(c);
        if (base == 0 || (base == ' ' && (out.empty() || out.back() == ' '))) {
            continue;
        }
        out += base;
    }
    if (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

namespace {
// Spellings of one artist, the first being the usual one. "chin muoi bay" is how speech recognition
// writes 97.
const std::vector<std::vector<std::string>>& Aliases() {
    static const std::vector<std::vector<std::string>> kAliases = {
        {"jack", "j97", "j 97", "jack j97", "jack j 97", "jack 97", "trinh tran phuong tuan",
         "jay 97", "jack jay chin muoi bay", "j chin muoi bay", "jay chin muoi bay",
         "jack chin muoi bay", "jay chin bay", "gi chin bay", "jack jay 97", "giac", "jac"},
        {"son tung m tp", "son tung", "son tung mtp", "m tp", "mtp", "sep tung",
         "son tung em ti pi", "tung m tp", "son tung mtv", "son tung m tv", "song tung",
         "song tung m tp", "song tung mtp"},
        {"dat g", "dat gi", "dat ge", "dat go", "dat gy", "dat dj"},
        {"hieuthuhai", "hieu thu hai", "hieu 2", "hieu thu 2", "hth"},
        {"k icm", "icm", "kicm", "k i c m", "ka i xi em"},
        {"my tam", "phan thi my tam", "hoa mi toc nau"},
        {"den vau", "den", "den da den"},
        {"soobin", "soobin hoang son", "hoang son"},
        {"mono", "nguyen viet hoang"},
        {"hoang thuy linh", "htl"},
        {"noo phuoc thinh", "noo"},
        {"dong nhi"},
        {"ho ngoc ha", "ha ho"},
        {"bich phuong"},
        {"duc phuc"},
        {"erik"},
        {"min"},
        {"amee"},
        {"vu", "vu hoang thai vu"},
        {"justatee", "jus ta tee"},
        {"binz"},
        {"rhymastic"},
        {"karik"},
        {"chi pu"},
        {"obito"},
        {"tlinh"},
        {"wren evans"},
        {"grey d"},
        {"mck", "nger"},
        {"low g"},
        {"trang"},
        {"da lab"},
        {"dan truong"},
        {"cam ly"},
        {"dam vinh hung", "mr dam"},
        {"ha anh tuan"},
        {"bui anh tuan"},
        {"trinh thang binh"},
        {"quang dung"},
        {"le quyen"},
        {"thanh tuyen"},
        {"nhu quynh"},
        {"quang le"},
        {"truc nhan"},
        {"toc tien"},
        {"dinh dung"},
        {"hoa minzy"},
        {"phan manh quynh"},
        {"orange"},
        {"quang hung masterd", "quang hung"},
        {"duong domic"},
        {"rhyder"},
        {"negav"},
        {"phuong my chi"},
        {"phuong ly"},
        {"tang duy tan"},
        {"hoang dung"},
        {"thinh suy"},
        {"chillies"},
        {"ngot"},
    };
    return kAliases;
}

std::string Canonical(const std::string& name) {
    const auto words = ArtistWords(name);
    std::string folded;
    for (const auto& word : words) {
        folded += (folded.empty() ? "" : " ") + word;
    }
    for (const auto& group : Aliases()) {
        if (std::find(group.begin(), group.end(), folded) != group.end()) {
            return group.front();
        }
    }
    return folded;
}

// Splits "Jack, K-ICM", "ICM & Jack" and "A feat. B".
std::vector<std::string> Credits(const std::string& name) {
    std::string text = name;
    for (const char* mark : {" feat. ", " feat ", " ft. ", " ft ", " x ", " X ", " Feat. ", " Ft. ",
                             " & ", "; ", " va ", " và "}) {
        for (size_t at; (at = text.find(mark)) != std::string::npos;) {
            text.replace(at, std::string(mark).size(), ",");
        }
    }
    std::vector<std::string> credits;
    std::istringstream stream(text);
    for (std::string credit; std::getline(stream, credit, ',');) {
        credit = Canonical(credit);
        if (!credit.empty()) {
            credits.push_back(credit);
        }
    }
    return credits;
}
}  // namespace

std::string ArtistKey(const std::string& name) { return Canonical(name); }

bool IsKnownArtist(const std::string& name) {
    const std::string folded = Fold(name);
    // Single everyday words are names only after "nhạc" or "của".
    static const std::vector<std::string> kEveryday = {"den",    "vu",   "min",  "trang",
                                                       "orange", "giac", "ngot", "noo",
                                                       "mono",   "tuan", "jac",  "hoang son"};
    if (Contains(kEveryday, folded)) {
        return false;
    }
    return std::any_of(
        Aliases().begin(), Aliases().end(),
        [&](const std::vector<std::string>& group) { return Contains(group, folded); });
}

bool SameArtist(const std::string& left, const std::string& right) {
    if (Canonical(left) == Canonical(right)) {
        return !Canonical(left).empty();
    }
    const auto a = Credits(left);
    const auto b = Credits(right);
    for (const auto& x : a) {
        for (const auto& y : b) {
            auto shorter = Words(x);
            auto longer = Words(y);
            if (shorter.size() > longer.size()) {
                std::swap(shorter, longer);
            }
            // A single word such as "Vu" is too common to match inside a longer name.
            if (x == y || (shorter.size() > 1 && ContainsAll(longer, shorter))) {
                return true;
            }
        }
    }
    return false;
}

int Match(const MusicQuery& query, const std::string& title, const std::string& uploader) {
    const std::string song = SpellNumbers(Fold(query.song));
    const auto song_words = Words(song);
    const auto artist_words = Words(Fold(query.artist));
    const std::string folded_title = SpellNumbers(Fold(title));
    const auto title_words = Words(folded_title);

    static const std::vector<std::string> kVariants = {
        "remix", "cover",  "karaoke", "edit",    "nightcore", "speed",
        "sped",  "slowed", "reverb",  "bootleg", "mashup",    "instrumental",
        "beat",  "pitch",  "pitched", "flip",    "vinahouse", "tribute",
        "mix",   "stem",   "snippet", "teaser",  "preview",   "wip"};
    for (const auto& variant : kVariants) {
        if (Contains(title_words, variant) && !Contains(song_words, variant)) {
            return 0;
        }
    }

    if (!query.artist.empty() && !SameArtist(query.artist, uploader)) {
        return 0;
    }
    if (song_words.empty()) {
        return query.artist.empty() ? 0 : 50;  // "play something by <artist>"
    }
    int misheard = 0;
    for (const auto& word : song_words) {
        if (!Contains(title_words, word)) {
            const bool close =
                song_words.size() > 1 &&
                std::any_of(title_words.begin(), title_words.end(),
                            [&](const std::string& other) { return OneLetterApart(word, other); });
            if (!close || ++misheard > 1) {
                return 0;
            }
        }
    }

    // "Song - Artist" posted by a different account is somebody else's recording.
    const size_t dash = title.find(" - ");
    if (dash != std::string::npos) {
        const std::string left = title.substr(0, dash);
        const std::string right = title.substr(dash + 3);
        if (!SameArtist(left, uploader) && !SameArtist(right, uploader)) {
            return 0;
        }
    }

    int extra = 0;
    for (const auto& word : title_words) {
        extra += !Contains(song_words, word) && !Contains(artist_words, word);
    }
    return std::max(10, 100 - 10 * extra - 15 * misheard);
}

int FindRequest(const std::string& speech, const std::string& title) {
    static const std::vector<std::string> kVerbs = {"mo",   "phat", "bat", "nghe",
                                                    "choi", "hat",  "play"};
    static const std::vector<std::string> kRefusals = {"dung", "tat", "khong", "ngung"};
    static constexpr size_t kLastVerbWord = 5;  // A request comes to the point early
    const std::string folded = " " + Fold(speech) + " ";
    for (const char* question :
         {" la ai ", " la gi ", " cua ai ", " ai hat ", " ai la ", " chua ", " bao gio "}) {
        if (folded.find(question) != std::string::npos) {
            return -1;
        }
    }
    const auto words = Words(SpellNumbers(folded));
    const auto wanted = Words(SpellNumbers(Fold(title)));
    if (wanted.empty()) {
        return -1;
    }
    size_t verb = 0;
    while (verb < words.size() && verb < kLastVerbWord && !Contains(kVerbs, words[verb])) {
        if (Contains(kRefusals, words[verb])) {
            return -1;
        }
        verb++;
    }
    if (verb >= words.size() || verb >= kLastVerbWord) {
        return -1;
    }
    for (size_t start = verb + 1; start + wanted.size() <= words.size(); start++) {
        int misheard = 0;
        for (size_t i = 0; i < wanted.size() && misheard < 2; i++) {
            if (words[start + i] != wanted[i]) {
                misheard +=
                    wanted.size() > 1 && OneLetterApart(words[start + i], wanted[i]) ? 1 : 2;
            }
        }
        if (misheard < 2) {
            return static_cast<int>(start);
        }
    }
    return -1;
}

bool IsSongCredit(const std::string& description) {
    const std::string text = " " + Fold(description) + " ";
    const auto has = [&](std::initializer_list<const char*> words) {
        return std::any_of(words.begin(), words.end(), [&](const char* word) {
            return text.find(" " + std::string(word) + " ") != std::string::npos;
        });
    };
    return has({"bai hat", "ca khuc", "dia don", "song", "single", "track", "recording"}) &&
           has({"cua", "do", "by"});
}

bool CreditNames(const std::string& description, const std::string& artist) {
    const std::string name = Fold(artist);
    // Shorter names also turn up inside ordinary words of a sentence.
    return name.size() >= 4 &&
           (" " + Fold(description) + " ").find(" " + name + " ") != std::string::npos;
}

}  // namespace music
