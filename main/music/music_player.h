#ifndef MUSIC_PLAYER_H
#define MUSIC_PLAYER_H

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "music_menu.h"
#include "music_provider.h"
#include "music_taste.h"
#include "openverse_provider.h"

// Searches the providers in order and streams the result. Sound comes out only while the device is
// idle, so a conversation pauses the music and it carries on afterwards.
class MusicPlayer {
public:
    static MusicPlayer& GetInstance();

    void AddProvider(std::unique_ptr<MusicProvider> provider);
    void RegisterTools();
    // Obeys plain music requests at once, without waiting for the server to call a tool.
    void OnUserSpeech(const std::string& text);
    // Shows the list to choose from: the page, such as "1/6", and rows of number and label. No rows
    // hide it. `marked` is the row that a button would choose, or -1.
    using MenuView = std::function<void(
        const std::string& page, const std::vector<std::pair<std::string, std::string>>& rows,
        int marked)>;
    // Without a view, a request that names nothing is left to the assistant.
    void SetMenuView(MenuView view) { menu_view_ = std::move(view); }
    // The list can be used with one button. Both do nothing and return false when it is not shown.
    bool MarkNextInMenu();
    bool ChooseMarkedInMenu();
    // Silences the music while an alarm rings.
    void Hold(bool hold) { held_ = hold; }
    void Stop() { Control("stop"); }
    // Playing, or looking for something to play: the network must stay fast.
    bool IsPlaying() const { return mode_ == Mode::kPlaying; }
    bool IsBusy() const { return mode_ == Mode::kPlaying || searching_ > 0; }

private:
    enum class Mode { kStopped, kPlaying, kPaused };

    std::vector<std::unique_ptr<MusicProvider>> providers_;
    TaskHandle_t task_ = nullptr;

    std::mutex mutex_;  // guards queue_ and index_
    std::vector<MusicTrack> queue_;
    size_t index_ = 0;

    std::atomic<Mode> mode_{Mode::kStopped};
    std::atomic<bool> held_{false};
    std::atomic<bool> skipped_{false};       // The user asked for the next song
    std::atomic<uint32_t> generation_{0};    // bumped to abandon the current track
    std::atomic<uint32_t> requested_ms_{0};  // When the music was asked for, 0 once it is heard
    // How to end the chat that asked for the music, so that it can be heard.
    enum class EndChat { kNo, kAfterReply, kNow };
    std::atomic<EndChat> end_request_{EndChat::kNo};

    // Used by the main task only
    MusicTaste taste_;
    MenuView menu_view_;
    std::unique_ptr<music::Menu> menu_;
    esp_timer_handle_t menu_timer_ = nullptr;
    bool menu_open_ = false;
    // The list answers the current request, so the assistant must not start something by itself.
    bool menu_answers_ = false;

    // One search at a time, on a task of its own. A newer request makes an older one void.
    struct Search;
    std::mutex search_mutex_;
    std::atomic<uint32_t> search_id_{0};
    std::atomic<int> searching_{0};  // Downloads give way while this is not zero
    OpenverseMoods moods_;           // Guarded by search_mutex_

    // The steps of OnUserSpeech(). Each returns true when the sentence needs nothing more.
    bool AnswerMenu(const std::string& text);
    bool PlayMentioned(const std::string& text);
    bool StartFromList(const std::string& text);
    bool ObeyRequest(const std::string& text);
    void ObeyCommand(const std::string& text);

    std::string Play(const MusicQuery& query);
    std::string PlayCollection(const std::string& kind);
    // Waits a little for the answer. A search that takes longer starts the music when it is done.
    std::string RunSearch(const MusicQuery& query, const std::string& kind);
    static void SearchTask(void* arg);
    void SearchSong(Search& search);
    bool Collect(const std::string& kind, std::vector<MusicTrack>& tracks);
    std::vector<MusicTrack> Resolve(const std::vector<MusicTaste::Entry>& entries);
    // Gives an opinion on the current track, or on the last one heard.
    bool Judge(int opinion);
    void SaveTaste();
    bool LoadMenu();
    bool OpenMenu();
    void ShowMenuPage();
    void CloseMenu();
    std::string DescribeMenu();
    void PlayChoice(const music::Menu::Choice& choice, EndChat end);
    std::string Control(const std::string& action);
    std::string Status();
    bool Skip(int step);
    void Resume(EndChat end);
    // `asked_ms` is when the user asked for it, 0 for now.
    void Start(std::vector<MusicTrack> tracks, EndChat end, uint32_t asked_ms = 0);

    void StartTask();
    void Run();
    // Returns true when the track played to its end.
    bool PlayTrack(const MusicTrack& track, uint32_t generation);
    // True when music may be heard now. Also ends the chat that asked for the music.
    bool MayPlay();
    static void ShowTrack(const MusicTrack& track);
    // Sends whole blocks to the speaker. Returns false if music had to be silent meanwhile.
    bool PushBlocks(std::vector<int16_t>& pending, size_t block, uint32_t generation);

    // Used by the player task only
    EndChat ending_ = EndChat::kNo;
    uint32_t heard_ms_ = 0;
    bool heard_reply_ = false;
    uint32_t quiet_since_ms_ = 0;
};

#endif  // MUSIC_PLAYER_H
