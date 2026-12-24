// Scores music command understanding on benchmarks/commands.tsv, read from standard input.
//   A  fixed phrases: "mở bài X", "mở bài X của Y", "mở nhạc Y", letter case ignored
//   B  the previous TriBot matcher: looks for a known title in the sentence
//   C  ParseIntent
// A song counts as right when it would select that title among the known ones, because a misheard
// title is corrected against real titles and not while parsing.
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "care_safety.h"
#include "music_intent.h"
#include "music_match.h"

using music::Fold;

struct Case {
    std::string category, command, kind, song, artist;
};
struct Answer {
    std::string kind = "none", song, artist;
};

static std::string Lower(std::string text) {
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] >= 'A' && text[i] <= 'Z')
            text[i] += 32;
    }
    return text;
}

static Answer FixedPhrases(const std::string& command) {
    const std::string bai = "Mở bài ", nhac = "Mở nhạc ", cua = " của ";
    Answer answer;
    if (command.rfind(bai, 0) == 0) {
        answer = {"song", command.substr(bai.size()), ""};
        if (const size_t at = answer.song.find(cua); at != std::string::npos) {
            answer.artist = answer.song.substr(at + cua.size());
            answer.song.resize(at);
        }
    } else if (command.rfind(nhac, 0) == 0) {
        answer = {"artist", "", command.substr(nhac.size())};
    }
    return answer;
}

static Answer KnownTitles(const std::string& command, const std::set<std::string>& titles) {
    for (const auto& title : titles) {
        if (music::FindRequest(command, title) >= 0)
            return {"song", title, ""};
    }
    return {};
}

static Answer Parse(const std::string& command) {
    using Kind = music::Intent::Kind;
    static const std::map<Kind, std::string> kNames = {
        {Kind::kNone, "none"},           {Kind::kSong, "song"},
        {Kind::kArtist, "artist"},       {Kind::kNewest, "newest"},
        {Kind::kFavorites, "favorites"}, {Kind::kLast, "last"},
        {Kind::kYesterday, "yesterday"}, {Kind::kTrending, "trending"},
        {Kind::kRadio, "radio"},         {Kind::kMood, "mood"},
        {Kind::kSurprise, "surprise"},   {Kind::kSameArtist, "same_artist"},
        {Kind::kLike, "like"},           {Kind::kDislike, "dislike"},
        {Kind::kForget, "forget"}};
    const auto intent = music::ParseIntent(command);
    return {kNames.at(intent.kind), intent.kind == Kind::kMood ? intent.mood : intent.song,
            intent.artist};
}

static const char* CommandName(const std::string& text) {
    static const char* kNames[] = {"none", "pause",    "stop",   "resume",
                                   "next", "previous", "louder", "quieter"};
    return kNames[static_cast<int>(music::ParseCommand(text))];
}

static bool Right(const Case& c, const Answer& a, const std::set<std::string>& titles, bool exact) {
    if (a.kind != c.kind)
        return false;
    if (exact)
        return Lower(a.song) == Lower(c.song) && Lower(a.artist) == Lower(c.artist);
    if (!c.artist.empty() && !a.artist.empty() && !music::SameArtist(a.artist, c.artist))
        return false;
    if (c.kind != "song" && !c.artist.empty() && a.artist.empty())
        return false;
    if (c.kind == "mood")
        return a.song == c.song;
    if (c.kind != "song" || Fold(a.song) == Fold(c.song))
        return true;
    if (c.category == "version")
        return false;
    std::string best;
    int score = 0;
    for (const auto& title : titles) {
        if (const int s = music::Match({a.song, ""}, title, "x"); s > score) {
            score = s;
            best = title;
        }
    }
    return best == c.song;
}

int main(int argc, char** argv) {
    std::vector<Case> cases;
    std::set<std::string> titles;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream stream(line);
        Case c;
        std::getline(stream, c.category, '\t');
        std::getline(stream, c.command, '\t');
        std::getline(stream, c.kind, '\t');
        std::getline(stream, c.song, '\t');
        std::getline(stream, c.artist, '\t');
        if (c.category == "exact")
            titles.insert(c.song);
        cases.push_back(c);
    }
    // Only these answers act without asking the assistant, so only these can do the wrong thing.
    static const std::set<std::string> kActing = {"favorites", "last",    "yesterday", "radio",
                                                  "like",      "dislike", "forget"};
    int acted = 0, acted_wrong = 0;
    std::map<std::string, std::vector<int>> table;
    for (const auto& c : cases) {
        Answer mine = Parse(c.command);
        bool right = Right(c, mine, titles, false);
        if (c.category == "player") {
            mine = {std::string("command:") + CommandName(c.command), "", ""};
            right = mine.kind == c.kind;
        } else if (c.category == "danger" || c.category == "safe") {
            mine = {care::SpeaksOfDanger(c.command) ? "danger" : "safe", "", ""};
            right = mine.kind == c.kind;
        }
        if (kActing.count(mine.kind) ||
            (mine.kind.rfind("command:", 0) == 0 && mine.kind != "command:none")) {
            acted++;
            acted_wrong += !right;
        }
        for (const auto& name : {c.category, std::string("total")}) {
            auto& row = table[name];
            row.resize(4);
            row[0]++;
            row[1] += Right(c, FixedPhrases(c.command), titles, true);
            row[2] += Right(c, KnownTitles(c.command, titles), titles, false);
            row[3] += right;
        }
        if (!right && argc < 2) {
            printf("MISS [%s] %s -> %s | %s | %s\n", c.category.c_str(), c.command.c_str(),
                   mine.kind.c_str(), mine.song.c_str(), mine.artist.c_str());
        }
    }
    printf("%-16s %5s %6s %6s %6s\n", "category", "n", "A", "B", "C");
    for (const auto& [name, r] : table) {
        printf("%-16s %5d %5.1f%% %5.1f%% %5.1f%%\n", name.c_str(), r[0], 100.0 * r[1] / r[0],
               100.0 * r[2] / r[0], 100.0 * r[3] / r[0]);
    }
    printf("acted on the device: %d, wrongly: %d\n", acted, acted_wrong);
    // As a test: `run_commands 77` fails below 77%, or when a sentence did the wrong thing.
    if (argc > 1) {
        const auto& total = table["total"];
        return acted_wrong > 0 || 100 * total[3] < std::atoi(argv[1]) * total[0];
    }
    return 0;
}
