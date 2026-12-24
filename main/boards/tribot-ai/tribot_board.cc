#include "application.h"
#include "button.h"
#include "companion.h"
#include "codecs/no_audio_codec.h"
#include "config.h"
#include "tribot_audio_codec.h"
#include "music/audius_provider.h"
#include "music/catalog_provider.h"
#include "music/local_provider.h"
#include "music/music_player.h"
#include "tribot_display.h"
#include "wifi_board.h"

#include <driver/spi_common.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <cJSON.h>

#define TAG "TriBotBoard"

class TriBotBoard : public WifiBoard {
private:
    Button boot_button_;
    TriBotDisplay* display_ = nullptr;
    std::unique_ptr<Companion> companion_;

    void InitializeDisplay() {
        spi_bus_config_t bus = {};
        bus.mosi_io_num = DISPLAY_MOSI_PIN;
        bus.miso_io_num = GPIO_NUM_NC;
        bus.sclk_io_num = DISPLAY_CLK_PIN;
        bus.quadwp_io_num = GPIO_NUM_NC;
        bus.quadhd_io_num = GPIO_NUM_NC;
        bus.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));

        esp_lcd_panel_io_handle_t io = nullptr;
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = 0;
        io_config.pclk_hz = DISPLAY_SPI_HZ;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &io));

        // The ST7789 driver issues the same addressing commands the ST7735 uses.
        esp_lcd_panel_handle_t panel = nullptr;
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_config, &panel));
        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
        ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
        SendSt7735Tuning(io);
        ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR));
        ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY));
        ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y));

        display_ = new TriBotDisplay(io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X,
                                     DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y,
                                     DISPLAY_SWAP_XY);
    }

    // Frame rate, power and gamma registers specific to the ST7735R/S.
    static void SendSt7735Tuning(esp_lcd_panel_io_handle_t io) {
        struct Command {
            uint8_t reg;
            uint8_t size;
            uint8_t data[16];
        };
        static const Command commands[] = {
            {0xB1, 3, {0x01, 0x2C, 0x2D}},
            {0xB2, 3, {0x01, 0x2C, 0x2D}},
            {0xB3, 6, {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D}},
            {0xB4, 1, {0x07}},
            {0xC0, 3, {0xA2, 0x02, 0x84}},
            {0xC1, 1, {0xC5}},
            {0xC2, 2, {0x0A, 0x00}},
            {0xC3, 2, {0x8A, 0x2A}},
            {0xC4, 2, {0x8A, 0xEE}},
            {0xC5, 1, {0x0E}},
            {0x3A, 1, {0x05}},
            {0xE0, 16, {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D,
                        0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10}},
            {0xE1, 16, {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D,
                        0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10}},
        };
        for (const auto& command : commands) {
            ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, command.reg, command.data, command.size));
        }
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.Schedule([this]() { Press(); });
        });
        boot_button_.OnLongPress([this]() {
            Application::GetInstance().Schedule([this]() {
                // Without a list, a slow press is still a press
                if (!MusicPlayer::GetInstance().ChooseMarkedInMenu() &&
                    Application::GetInstance().GetDeviceState() != kDeviceStateStarting) {
                    Press();
                }
            });
        });
    }

    void Press() {
        if (!companion_->Dismiss() && !MusicPlayer::GetInstance().MarkNextInMenu()) {
            Application::GetInstance().ToggleChatState();
        }
    }

    void InitializeMusic() {
        // Search replies parse into thousands of small nodes; keep them out of internal RAM.
        cJSON_Hooks hooks = {
            .malloc_fn = [](size_t size) {
                return heap_caps_malloc_prefer(size, 2, MALLOC_CAP_SPIRAM, MALLOC_CAP_DEFAULT);
            },
            .free_fn = free,
        };
        cJSON_InitHooks(&hooks);

        auto& music = MusicPlayer::GetInstance();
        music.SetMenuView([this](const auto& page, const auto& rows, int marked) {
            display_->ShowMenu(page, rows, marked);
        });
        music.AddProvider(std::make_unique<LocalProvider>());
        music.AddProvider(std::make_unique<AudiusProvider>());
        music.AddProvider(std::make_unique<CatalogProvider>());
        music.RegisterTools();
    }

public:
    TriBotBoard() : boot_button_(BOOT_BUTTON_GPIO, false, 700) {
        InitializeDisplay();
        InitializeButtons();
        InitializeMusic();
        display_->SetSoundMeter(&static_cast<TriBotAudioCodec*>(GetAudioCodec())->output_meter());
        companion_ = std::make_unique<Companion>(display_);
        companion_->Start();
    }

    void SetPowerSaveLevel(PowerSaveLevel level) override {
        // The end of a chat asks for low power, which would starve the music stream.
        const bool streaming = level == PowerSaveLevel::LOW_POWER && MusicPlayer::GetInstance().IsBusy();
        WifiBoard::SetPowerSaveLevel(streaming ? PowerSaveLevel::PERFORMANCE : level);
    }

    void OnUserSpeech(const std::string& text) override {
        if (!companion_->OnUserSpeech(text)) {
            MusicPlayer::GetInstance().OnUserSpeech(text);
        }
    }

    AudioCodec* GetAudioCodec() override {
        static TriBotAudioCodec codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
                                         AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK,
                                         AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK,
                                         AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        return &codec;
    }

    Display* GetDisplay() override { return display_; }
};

DECLARE_BOARD(TriBotBoard);
