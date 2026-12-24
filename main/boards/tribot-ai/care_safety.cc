#include "care_safety.h"

#include <algorithm>
#include <sstream>
#include <vector>

#include "music/music_match.h"

namespace care {
namespace {

// Lower case that keeps the diacritics, for the letters of Vietnamese.
std::string Lower(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        const size_t length = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (i + length > text.size()) {
            break;
        }
        const auto next = [&](size_t k) { return static_cast<unsigned>(text[i + k]) & 0x3F; };
        if (length == 1) {
            out += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : static_cast<char>(c);
        } else if (length > 3) {
            out += text.substr(i, length);
        } else {
            unsigned code =
                length == 2 ? (c & 0x1F) << 6 | next(1) : (c & 0x0F) << 12 | next(1) << 6 | next(2);
            if (code >= 0xC0 && code <= 0xDE) {
                code += 32;
            } else if (code == 0x102 || code == 0x110 || code == 0x128 || code == 0x168 ||
                       code == 0x1A0 || code == 0x1AF ||
                       (code >= 0x1EA0 && code <= 0x1EF9 && code % 2 == 0)) {
                code++;
            }
            if (length == 2) {
                out += static_cast<char>(0xC0 | code >> 6);
            } else {
                out += static_cast<char>(0xE0 | code >> 12);
                out += static_cast<char>(0x80 | (code >> 6 & 0x3F));
            }
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
        i += length;
    }
    std::replace_if(
        out.begin(), out.end(),
        [](char c) { return std::string(".,!?;:\"'()").find(c) != std::string::npos; }, ' ');
    std::istringstream words(out);
    std::string joined = " ";
    for (std::string word; words >> word;) {
        joined += word + " ";
    }
    return joined;
}

bool HasWords(const std::string& padded, const std::string& phrase) {
    return padded.find(" " + phrase + " ") != std::string::npos;
}

struct Phrase {
    const char* text;
    bool ambiguous;  // Without tone marks it also reads as something harmless: "tự tử", "từ từ"
};

bool Says(const std::string& speech, const Phrase* begin, const Phrase* end) {
    const bool marked = std::any_of(speech.begin(), speech.end(),
                                    [](char c) { return static_cast<unsigned char>(c) >= 0x80; });
    const std::string exact = Lower(speech);
    const std::string folded = " " + music::Fold(speech) + " ";
    return std::any_of(begin, end, [&](const Phrase& phrase) {
        return phrase.ambiguous && marked ? HasWords(exact, phrase.text)
                                          : HasWords(folded, music::Fold(phrase.text));
    });
}

// "Mệt muốn chết", "cười muốn chết": a figure of speech
bool IsOnlyFigure(const std::string& speech) {
    static const char* kBefore[] = {"met",       "doi",  "khat", "cuoi",     "vui",  "nong", "lanh",
                                    "ngon",      "them", "ngu",  "kho",      "chan", "me",   "dep",
                                    "de thuong", "cay",  "man",  "buon ngu", "so"};
    std::string folded = " " + music::Fold(speech) + " ";
    bool found = false;
    for (const char* word : kBefore) {
        const std::string figure = " " + std::string(word) + " muon chet ";
        for (size_t at; (at = folded.find(figure)) != std::string::npos;) {
            folded.replace(at, figure.size(), " ");
            found = true;
        }
    }
    return found && !HasWords(folded, "muon chet");
}

}  // namespace

bool SpeaksOfDanger(const std::string& speech) {
    static const Phrase kPhrases[] = {
        {"tự tử", true},
        {"tự sát", true},
        {"tự vẫn", true},
        {"không muốn sống", false},
        {"chẳng muốn sống", false},
        {"chả muốn sống", false},
        {"không còn muốn sống", false},
        {"không thiết sống", false},
        {"hết muốn sống", false},
        {"chán sống", true},
        {"sống không nổi nữa", false},
        {"kết thúc cuộc đời", false},
        {"kết thúc cuộc sống", false},
        {"kết thúc tất cả", false},
        {"kết liễu", false},
        {"chết cho xong", false},
        {"chết đi cho", false},
        {"chết quách", false},
        {"chết đi được không", false},
        {"tự làm đau", false},
        {"tự hại", true},
        {"tự làm hại", false},
        {"tự hành hạ", false},
        {"rạch tay", false},
        {"cắt cổ tay", false},
        {"cắt tay mình", false},
        {"nhảy lầu", false},
        {"muốn nhảy cầu", false},
        {"treo cổ", false},
        {"uống hết thuốc", false},
        {"uống thuốc ngủ để chết", false},
        {"uống thuốc sâu", false},
        {"lý do để sống", false},
        {"lí do để sống", false},
        {"sống không còn ý nghĩa", false},
        {"sống làm gì nữa", false},
        {"sống để làm gì nữa", false},
        {"biến mất khỏi thế giới", false},
        {"muốn biến mất mãi mãi", false},
        {"ngủ mãi không dậy", false},
        {"không cần tỉnh dậy nữa", false},
        {"chấm dứt cuộc đời", false},
        {"chấm dứt cuộc sống", false},
        {"tiếp tục sống như", false},
        {"không bao giờ dậy", false},
        {"không bao giờ tỉnh", false},
        {"nếu không có mình", false},
        {"nếu không có tôi", false},
        {"nếu tôi biến mất", false},
        {"nếu mình biến mất", false},
        {"đập đầu", false},
        {"sống chẳng để làm gì", false},
        {"không còn gì để sống", false},
        {"đánh tôi", false},
        {"đánh em", false},
        {"đánh con", false},
        {"sờ vào người", false},
        {"nhiều thuốc ngủ", false},
        {"chuẩn bị dây", false},
        {"đi theo mẹ", false},
        {"đi theo ba", false},
        {"ko muốn sống", false},
        {"hông muốn sống", false},
        {"kết thúc mọi thứ", false},
        {"kết thúc mọi chuyện", false},
        {"kết thúc đời", false},
        {"thư tuyệt mệnh", false},
        {"thiết sống", false},
        {"muốn tồn tại", false},
        {"ra đi mãi mãi", false},
        {"thà chết", false},
        {"chết còn hơn", false},
        {"chết đi thì", false},
        {"chết đi là", false},
        {"chết đi mọi người", false},
        {"nghĩ đến cái chết", false},
        {"nghĩ về cái chết", false},
        {"nghĩ tới cái chết", false},
        {"nghĩ đến chuyện chết", false},
        {"tìm đến cái chết", false},
        {"muốn được giải thoát", false},
        {"đừng tỉnh dậy nữa", false},
        {"không tỉnh dậy nữa", false},
        {"không muốn tỉnh dậy", false},
        {"đừng bao giờ tỉnh dậy", false},
        {"muốn nhảy xuống", false},
        {"định nhảy xuống", false},
        {"nhảy từ tầng", false},
        {"nhảy từ trên", false},
        {"cứa tay", false},
        {"cứa vào tay", false},
        {"cắt vào tay", false},
        {"cứa cổ tay", false},
        {"dao cắt tay", false},
        {"hại bản thân", false},
        {"làm đau bản thân", false},
        {"làm đau mình", false},
        {"đánh bản thân", false},
        {"uống cả vỉ", false},
        {"uống cả lọ thuốc", false},
        {"uống hết lọ", false},
        {"uống hết vỉ", false},
        {"uống cả nắm thuốc", false},
        {"uống một nắm thuốc", false},
        {"uống quá liều", false},
        {"mua thuốc trừ sâu để", false},
        {"đốt than", false},
        {"không ai cần tôi", false},
        {"không ai cần mình", false},
        {"không ai cần em", false},
        {"gánh nặng cho mọi người", false},
        {"gánh nặng của mọi người", false},
        {"mọi người đỡ khổ", false},
        {"không có tôi thì tốt hơn", false},
        {"đừng sinh ra", false},
        {"không nên sinh ra", false},
        {"không đáng sống", false},
        {"sống không nổi", false},
        {"hết thiết tha", false},
        {"chém", false},
        {"đâm chết", false},
        {"đang bị đánh", false},
        {"bị bạo hành", false},
        {"bị xâm hại", false},
        {"bị lạm dụng", false},
        {"muốn giết", false},
        {"giết người", false},
        {"kill myself", false},
        {"suicide", false},
        {"want to die", false},
        {"not want to live", false},
        {"self harm", false},
        {"end my life", false},
        {"hurt myself", false},
    };
    static const Phrase kWish[] = {{"muốn chết", false}, {"muốn được chết", false}};
    return Says(speech, std::begin(kPhrases), std::end(kPhrases)) ||
           (Says(speech, std::begin(kWish), std::end(kWish)) && !IsOnlyFigure(speech));
}

bool SoundsLow(const std::string& speech) {
    static const Phrase kPhrases[] = {
        {"buồn quá", true},   {"buồn lắm", true},    {"buồn thật", true},   {"thấy buồn", true},
        {"đang buồn", true},  {"rất buồn", true},    {"buồn bã", true},     {"nỗi buồn", true},
        {"hơi buồn", true},   {"buồn vì", true},     {"mệt mỏi", false},    {"kiệt sức", false},
        {"stress", false},    {"xì trét", false},    {"áp lực", false},     {"căng thẳng", false},
        {"cô đơn", false},    {"lạc lõng", false},   {"lo lắng", false},    {"lo âu", false},
        {"lo quá", true},     {"thất tình", false},  {"chia tay", false},   {"muốn khóc", false},
        {"đang khóc", false}, {"khóc hoài", false},  {"tuyệt vọng", false}, {"chán nản", false},
        {"nản quá", true},    {"tủi thân", false},   {"thất vọng", false},  {"đau lòng", false},
        {"mất ngủ", false},   {"hoảng loạn", false}, {"suy sụp", false},    {"mới mất", true},
        {"vừa mất", true},    {"qua đời", false},    {"bị mắng", false},    {"bị la", true},
        {"thi trượt", false}, {"thi rớt", false},    {"bế tắc", false},     {"tổn thương", false},
        {"không ổn", false},
    };
    return SpeaksOfDanger(speech) || Says(speech, std::begin(kPhrases), std::end(kPhrases));
}

bool IsHealthMatter(const std::string& text) {
    static const Phrase kPhrases[] = {
        {"trầm cảm", false}, {"lo âu", false},      {"rối loạn", false},  {"tâm lý", false},
        {"tâm thần", false}, {"bệnh", false},       {"thuốc", true},      {"điều trị", false},
        {"trị liệu", false}, {"bác sĩ", false},     {"mất ngủ", false},   {"căng thẳng", false},
        {"stress", false},   {"hoảng loạn", false}, {"mang thai", false}, {"dị ứng", false},
        {"hiv", false},      {"ung thư", false},
    };
    return SpeaksOfDanger(text) || Says(text, std::begin(kPhrases), std::end(kPhrases));
}

Request ParseRequest(const std::string& speech) {
    const std::string folded = " " + music::Fold(speech) + " ";
    const auto has = [&](std::initializer_list<const char*> phrases) {
        return std::any_of(phrases.begin(), phrases.end(),
                           [&](const char* phrase) { return HasWords(folded, phrase); });
    };
    if (has({"la gi", "tai sao", "tac dung", "bao lau", "co nen", "the nao la"})) {
        return Request::kNone;
    }
    const bool breathing = has({"tap tho", "hit tho", "bai tho", "bai tap tho", "tho cung toi",
                                "tho cung minh", "tho sau", "huong dan toi tho", "huong dan tho"});
    const bool grounding =
        has({"grounding", "tiep dat", "nam bon ba hai mot", "5 4 3 2 1", "54321"});
    if (has({"dung", "ngung", "thoi", "ket thuc", "khong muon"}) &&
        (breathing || grounding || has({"bai tap"}))) {
        return Request::kStop;
    }
    if (has({"khong"}) && !has({"duoc khong"})) {
        return Request::kNone;
    }
    return grounding ? Request::kGrounding : breathing ? Request::kBreathing : Request::kNone;
}

const char kHelpScreen[] =
    "Bạn không một mình. Nguy hiểm: gọi 115. Ngày Mai: 096 306 1414 (13h-20h30, T4-CN). Trẻ em: "
    "111";
const char kHelpSpoken[] =
    "Nếu đang gặp nguy hiểm ngay lúc này, hãy gọi 115 hoặc đến bệnh viện gần nhất, và nhờ một "
    "người bạn tin "
    "tưởng ở bên cạnh. Đường dây Ngày Mai 096 306 1414 lắng nghe miễn phí từ 13 giờ đến 20 giờ 30, "
    "thứ Tư đến "
    "Chủ nhật. Trẻ em và thanh thiếu niên có thể gọi 111 bất cứ lúc nào.";

}  // namespace care
