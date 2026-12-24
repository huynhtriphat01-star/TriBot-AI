#ifndef MUSIC_MENU_H
#define MUSIC_MENU_H

#include <string>
#include <utility>
#include <vector>

#include "music_provider.h"

namespace music {

// True when a sentence asks for music without saying which, or asks what there is to choose from.
bool WantsMenu(const std::string& speech);

// A numbered list to choose stored music from by voice: the artists, a mix of everything, then
// every song. Numbers stay the same on every page.
class Menu {
public:
    static constexpr size_t kRows = 5;

    struct Item {
        std::string label;
        std::vector<size_t> songs;  // Positions in the library
    };
    struct Choice {
        enum class Kind { kNone, kPlay, kPage, kClose };
        Kind kind = Kind::kNone;
        bool mix = false;  // Take turns between the groups
        std::vector<std::vector<size_t>> groups;
    };

    explicit Menu(const std::vector<MusicTrack>& library);

    const std::vector<Item>& items() const { return items_; }
    size_t pages() const { return (items_.size() + kRows - 1) / kRows; }
    size_t page() const { return page_; }
    void Rewind() { page_ = 0; }
    // The rows of the current page: number and label.
    std::vector<std::pair<std::string, std::string>> Rows() const;

    // Understands an answer while the list is on the screen: a number, a name, "mix 1 với 2" or
    // "trang sau". Anything longer or unclear gives kNone.
    Choice Choose(const std::string& speech);
    // Understands "mix Jack với Sơn Tùng" at any time. Gives kNone when an artist is not stored.
    Choice Mix(const std::string& speech) const;
    // One song of each group in turn.
    static std::vector<size_t> Interleave(const std::vector<std::vector<size_t>>& groups);

private:
    std::vector<MusicTrack> library_;  // Titles and pointers; the sound stays in flash
    std::vector<Item> items_;
    size_t artists_ = 0;  // The first items are artists, then comes the mix of everything
    size_t page_ = 0;

    // The artists named in the sentence, in that order.
    std::vector<size_t> FindArtists(const std::vector<std::string>& words) const;
    Choice MixAll() const;
};

}  // namespace music

#endif  // MUSIC_MENU_H
