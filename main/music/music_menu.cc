#include "music_menu.h"

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <sstream>

#include "music_intent.h"
#include "music_match.h"

namespace music {
namespace {

std::vector<std::string> Split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::istringstream stream(text);
    for (std::string part; std::getline(stream, part, separator);) {
        const size_t first = part.find_first_not_of(' ');
        if (first != std::string::npos) {
            parts.push_back(part.substr(first, part.find_last_not_of(' ') - first + 1));
        }
    }
    return parts;
}

bool Has(const std::string& folded, std::initializer_list<const char*> phrases) {
    const std::string text = " " + folded + " ";
    return std::any_of(phrases.begin(), phrases.end(), [&](const char* phrase) {
        return text.find(" " + std::string(phrase) + " ") != std::string::npos;
    });
}

bool IsFiller(const std::string& word) {
    static const char* const kFillers[] = {
        "so",  "thu",  "bai",  "chon",   "mo",   "phat", "bat",  "nghe", "cho", "toi", "minh",
        "tui", "di",   "nhe",  "nha",    "a",    "cai",  "lua",  "muon", "la",  "voi", "va",
        "mix", "tron", "cung", "ban",    "nhac", "choi", "hat",  "ca",   "si",  "cua", "u",
        "o",   "em",   "anh",  "tribot", "oi",   "roi",  "luon", "lay",  "ok"};
    return std::any_of(std::begin(kFillers), std::end(kFillers),
                       [&](const char* filler) { return word == filler; });
}

int Unit(const std::string& word) {
    static const std::pair<const char*, int> kUnits[] = {
        {"mot", 1}, {"hai", 2}, {"ba", 3},  {"bon", 4}, {"tu", 4},  {"nam", 5},
        {"lam", 5}, {"sau", 6}, {"bay", 7}, {"tam", 8}, {"chin", 9}};
    for (const auto& [name, value] : kUnits) {
        if (word == name) {
            return value;
        }
    }
    return 0;
}

// Reads "số 2", "bài mười hai" or "mix một với ba". Any other word means that it is no plain
// answer.
std::vector<size_t> ReadNumbers(const std::vector<std::string>& words) {
    std::vector<size_t> numbers;
    int current = 0;
    bool tens = false;
    const auto finish = [&]() {
        if (current > 0) {
            numbers.push_back(current);
        }
        current = 0;
        tens = false;
    };
    for (const auto& word : words) {
        if (word.find_first_not_of("0123456789") == std::string::npos) {
            finish();
            current = word.size() <= 3 ? std::atoi(word.c_str()) : 0;
            finish();
        } else if (word == "muoi") {
            if (tens || current > 9) {
                finish();
            }
            current = current > 0 ? current * 10 : 10;
            tens = true;
        } else if (const int unit = Unit(word); unit > 0) {
            if (!tens) {
                finish();
            }
            current += unit;
            if (tens) {
                finish();
            }
        } else if (IsFiller(word)) {
            finish();
        } else {
            return {};
        }
    }
    finish();
    return numbers;
}

// "Sau" (next) and "sáu" (six) look the same once folded.
bool SaysNext(const std::string& speech) {
    std::istringstream stream(speech);
    for (std::string token; stream >> token;) {
        token.erase(std::remove_if(token.begin(), token.end(),
                                   [](char c) { return c == '.' || c == ',' || c == '!'; }),
                    token.end());
        if (token == "sau" || token == "Sau") {
            return true;
        }
    }
    return false;
}

}  // namespace

bool WantsMenu(const std::string& speech) {
    const std::string folded = Fold(speech);
    if (Has(folded, {"thich", "bao thuc", "nhac nho", "nhac lich", "dung", "khong muon", "tat",
                     "tu chon"})) {
        return false;
    }
    if (Has(folded, {"danh sach nhac", "danh sach bai", "danh sach cac bai", "danh sach ca si",
                     "list nhac", "list bai", "menu nhac", "co nhung bai", "co cac bai",
                     "co bai gi", "co bai nao", "co nhac gi", "co nhung nhac", "goi y nhac",
                     "goi y bai", "goi y vai bai", "nghe gi bay gio", "chon nhac"})) {
        return true;
    }
    const Intent intent = ParseIntent(speech);
    return intent.kind == Intent::Kind::kSurprise && !intent.any;
}

Menu::Menu(const std::vector<MusicTrack>& library) : library_(library) {
    // List as few artists as cover every song, so a guest singer gets no line of their own.
    struct Name {
        std::string text, key;
        std::vector<size_t> songs;
    };
    std::vector<Name> names;
    for (size_t i = 0; i < library_.size(); i++) {
        for (const auto& text : Split(library_[i].artist, ',')) {
            const std::string key = ArtistKey(text);
            auto name = std::find_if(names.begin(), names.end(),
                                     [&](const Name& known) { return known.key == key; });
            if (name == names.end()) {
                name = names.insert(names.end(), Name{text, key, {}});
            }
            if (name->songs.empty() || name->songs.back() != i) {
                name->songs.push_back(i);
            }
        }
    }
    std::vector<bool> covered(library_.size(), false);
    while (true) {
        const Name* best = nullptr;
        size_t most = 0;
        for (const auto& name : names) {
            const size_t added = std::count_if(name.songs.begin(), name.songs.end(),
                                               [&](size_t i) { return !covered[i]; });
            if (added > most) {
                most = added;
                best = &name;
            }
        }
        if (best == nullptr) {
            break;
        }
        for (const size_t song : best->songs) {
            covered[song] = true;
        }
        items_.push_back({best->text, best->songs});
        keys_.push_back(best->key);
    }
    artists_ = items_.size();
    if (artists_ > 1) {
        Item all{"Trộn tất cả", {}};
        for (size_t i = 0; i < library_.size(); i++) {
            all.songs.push_back(i);
        }
        items_.push_back(std::move(all));
    }
    // Songs in the order of their artists
    std::fill(covered.begin(), covered.end(), false);
    for (size_t artist = 0; artist < artists_; artist++) {
        const std::vector<size_t> songs = items_[artist].songs;
        for (const size_t song : songs) {
            if (!covered[song]) {
                covered[song] = true;
                items_.push_back({library_[song].title, {song}});
            }
        }
    }
}

std::vector<std::pair<std::string, std::string>> Menu::Rows() const {
    std::vector<std::pair<std::string, std::string>> rows;
    for (size_t i = page_ * kRows; i < std::min(items_.size(), (page_ + 1) * kRows); i++) {
        rows.emplace_back(std::to_string(i + 1), items_[i].label);
    }
    return rows;
}

std::vector<size_t> Menu::FindArtists(const std::vector<std::string>& words) const {
    std::vector<size_t> found;
    for (size_t start = 0; start < words.size(); start++) {
        std::string name;
        for (size_t end = start; end < std::min(words.size(), start + 4); end++) {
            name += (name.empty() ? "" : " ") + words[end];
            const size_t i = std::find(keys_.begin(), keys_.end(), ArtistKey(name)) - keys_.begin();
            if (i < keys_.size() && std::find(found.begin(), found.end(), i) == found.end()) {
                found.push_back(i);
            }
        }
    }
    return found;
}

void Menu::MarkNext() {
    mark_ = marked_ ? (mark_ + 1) % items_.size() : page_ * kRows;
    marked_ = true;
    page_ = mark_ / kRows;
}

Menu::Choice Menu::Pick(size_t item) const {
    if (artists_ > 1 && item == artists_) {
        return MixAll();
    }
    Choice choice;
    choice.kind = Choice::Kind::kPlay;
    choice.groups.push_back(items_[item].songs);
    return choice;
}

Menu::Choice Menu::MixAll() const {
    Choice choice;
    choice.kind = Choice::Kind::kPlay;
    choice.mix = true;
    std::vector<bool> used(library_.size(), false);
    for (size_t i = 0; i < artists_; i++) {
        choice.groups.emplace_back();
        for (const size_t song : items_[i].songs) {
            if (!used[song]) {
                used[song] = true;
                choice.groups.back().push_back(song);
            }
        }
    }
    return choice;
}

Menu::Choice Menu::Mix(const std::string& speech) const {
    Choice choice;
    std::string folded = Fold(speech);
    for (const char* polite : {" duoc khong", " duoc ko"}) {
        if (const size_t at = folded.rfind(polite); at != std::string::npos) {
            folded.erase(at);
        }
    }
    if (Has(folded,
            {"khong", "dung", "ngung", "tat", "la gi", "la ai", "ai hat", "chua", "tai sao"})) {
        return choice;
    }
    const auto words = Split(folded, ' ');
    const auto artists = FindArtists(words);
    const bool asked = Has(folded, {"mix", "tron", "xen ke", "lien khuc", "ket hop"});
    if (artists.size() < 2) {
        const bool everything =
            Has(folded,
                {"mix nhac", "mix tat ca", "mix het", "mix list", "mix danh sach", "mix cac bai",
                 "tron nhac", "tron tat ca", "tron het", "tron danh sach", "tron cac bai"});
        // "Mix Jack với ..." someone who is not stored: the assistant has to say so.
        if (!everything || !artists.empty() || Has(folded, {"voi", "va", "cung", "cua"})) {
            return choice;
        }
        return MixAll();
    }
    const bool plural = Has(folded, {"cac bai", "nhung bai", "may bai"});
    const bool plain =
        Has(folded, {"mo", "phat", "bat", "nghe", "choi"}) && (!Has(folded, {"bai"}) || plural);
    if (!asked && !plain) {
        return choice;
    }
    choice.kind = Choice::Kind::kPlay;
    choice.mix = true;
    for (const size_t artist : artists) {
        choice.groups.push_back(items_[artist].songs);
    }
    return choice;
}

Menu::Choice Menu::Choose(const std::string& speech) {
    using Kind = Choice::Kind;
    Choice choice;
    const std::string folded = Fold(speech);
    auto words = Split(folded, ' ');
    if (words.empty() || words.size() > 12) {
        return choice;
    }
    if (folded == "thoi" || Has(folded, {"khong nghe", "thoi khoi", "thoi khong", "dong danh sach",
                                         "tat danh sach", "huy"})) {
        choice.kind = Kind::kClose;
        return choice;
    }

    const bool about_page = Has(folded, {"trang"});
    const auto turn = [&](size_t page) {
        page_ = page % pages();
        marked_ = false;
        choice.kind = Kind::kPage;
        return choice;
    };
    if (Has(folded, {"trang truoc", "quay lai", "lui lai"})) {
        return turn(page_ + pages() - 1);
    }
    // "Trang sau" often comes back as "chân sâu" or "trăng sâu".
    const bool misheard_next =
        words.size() == 2 && words[1] == "sau" && !IsFiller(words[0]) && Unit(words[0]) == 0;
    if (words.size() <= 6 &&
        (misheard_next || SaysNext(speech) ||
         Has(folded, {"trang tiep", "trang ke", "xem tiep", "xem them", "con gi nua", "con bai nao",
                      "qua trang", "tiep theo"}))) {
        return turn(page_ + 1);
    }
    if (about_page) {
        words.erase(std::remove(words.begin(), words.end(), "trang"), words.end());
        const auto numbers = ReadNumbers(words);
        return numbers.size() == 1 && numbers[0] <= pages() ? turn(numbers[0] - 1) : choice;
    }

    const auto numbers = ReadNumbers(words);
    if (!numbers.empty()) {
        if (std::any_of(numbers.begin(), numbers.end(),
                        [&](size_t number) { return number > items_.size(); })) {
            return choice;
        }
        if (numbers.size() == 1) {
            return Pick(numbers[0] - 1);
        }
        choice.kind = Kind::kPlay;
        choice.mix = true;
        for (const size_t number : numbers) {
            choice.groups.push_back(items_[number - 1].songs);
        }
        return choice;
    }

    if (choice = Mix(speech); choice.kind != Kind::kNone) {
        return choice;
    }
    if (Has(folded, {"tron tat ca", "tat ca"}) && artists_ > 1) {
        return MixAll();
    }
    if (Has(folded, {"khong", "dung", "tat", "la ai", "la gi", "ai hat"})) {
        return choice;
    }

    // A name alone, without "mở bài": compare it as it is, then without the polite words around it.
    size_t begin = 0;
    size_t end = words.size();
    while (true) {
        std::string name;
        for (size_t i = begin; i < end; i++) {
            name += (name.empty() ? "" : " ") + words[i];
        }
        if (const auto key = std::find(keys_.begin(), keys_.end(), ArtistKey(name));
            key != keys_.end()) {
            choice.kind = Kind::kPlay;
            choice.groups.push_back(items_[key - keys_.begin()].songs);
            return choice;
        }
        int best = 0;
        size_t song = 0;
        for (size_t i = 0; i < library_.size(); i++) {
            const int score = Match({name, ""}, library_[i].title, library_[i].artist);
            if (score > best) {
                best = score;
                song = i;
            }
        }
        // At most two words of the title may be missing.
        if (best >= 80 && (end - begin > 1 || best == 100)) {
            choice.kind = Kind::kPlay;
            choice.groups.push_back({song});
            return choice;
        }
        if (begin < end && IsFiller(words[begin])) {
            begin++;
        } else if (begin < end && IsFiller(words[end - 1])) {
            end--;
        } else {
            return choice;
        }
    }
}

std::vector<size_t> Menu::Interleave(const std::vector<std::vector<size_t>>& groups) {
    std::vector<size_t> mixed;
    size_t longest = 0;
    for (const auto& group : groups) {
        longest = std::max(longest, group.size());
    }
    for (size_t i = 0; i < longest; i++) {
        for (const auto& group : groups) {
            if (i < group.size() &&
                std::find(mixed.begin(), mixed.end(), group[i]) == mixed.end()) {
                mixed.push_back(group[i]);
            }
        }
    }
    return mixed;
}

}  // namespace music
