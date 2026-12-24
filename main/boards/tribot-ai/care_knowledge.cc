#include "care_knowledge.h"

#include <iterator>

namespace care {
namespace {
struct Card {
    const char* topic;
    const char* text;
    const char* source;
};

// Contains public sector information licensed under the Open Government Licence v3.0 (NHS website).
constexpr Card kCards[] = {
    {"stress",
     "Tìm xem điều gì đang gây căng thẳng, rồi tập trung vào phần mình kiểm soát được. Chia nhỏ "
     "việc, đặt mục tiêu "
     "vừa sức, đừng làm mọi thứ cùng lúc. Vận động, dành thời gian cho mình và nói chuyện với "
     "người tin cậy đều có thể "
     "giúp. Tránh dựa vào rượu, thuốc lá. Nếu đã thử mà vẫn khó chịu đựng, nên gặp bác sĩ.",
     "nhs.uk: Stress; 10 stress busters"},
    {"breathing",
     "Ngồi hoặc nằm thoải mái, hít vào nhẹ nhàng bằng mũi, đếm từ 1 đến 5, rồi thở ra bằng miệng, "
     "đếm từ 1 đến 5. Không "
     "gắng sức, chưa đếm được tới 5 cũng không sao. Làm ít nhất 5 phút, đều đặn mỗi ngày thì có "
     "ích nhất.",
     "nhs.uk: Breathing exercises for stress"},
    {"grounding",
     "Khi thấy quá tải, lần lượt để ý 5 thứ nhìn thấy, 4 thứ chạm được, 3 âm thanh, 2 mùi và 1 vị.",
     "hey.nhs.uk: 5-4-3-2-1 Grounding Technique"},
    {"worry",
     "Ba bước: bắt lấy ý nghĩ, kiểm tra, rồi đổi. Tự hỏi: chuyện đó có khả năng xảy ra đến đâu, "
     "bằng chứng là gì, còn cách "
     "giải thích nào khác, mình sẽ nói gì với một người bạn đang nghĩ như vậy? Rồi thử thay bằng "
     "một ý nghĩ cân bằng hơn.",
     "nhs.uk Every Mind Matters: Reframing unhelpful thoughts"},
    {"problem_solving",
     "Tách điều thay đổi được khỏi điều không thay đổi được. Chọn một việc thật sự tạo ra khác "
     "biệt, làm trước, để việc ít "
     "quan trọng lại sau. Chấp nhận rằng không đủ thời gian cho tất cả.",
     "nhs.uk: 10 stress busters"},
    {"connection",
     "Bạn bè, gia đình và đồng nghiệp có thể giúp nhìn vấn đề theo cách khác. Thử nhắn cho một "
     "người bạn tin tưởng, hoặc rủ "
     "ai đó làm một việc cùng nhau. Giúp người khác một việc nhỏ cũng là một cách kết nối.",
     "nhs.uk: 10 stress busters"},
    {"activity",
     "Vận động không làm căng thẳng biến mất, nhưng có thể làm cảm xúc bớt dữ dội và đầu óc rõ "
     "hơn. Bắt đầu thật nhỏ với một "
     "việc bạn vốn thích, và đặt một thời điểm cụ thể để làm.",
     "nhs.uk: 10 stress busters"},
    {"gratitude", "Cuối ngày, thử viết ra 3 điều đã diễn ra tốt đẹp hoặc bạn thấy biết ơn.",
     "nhs.uk: 10 stress busters"},
};
}  // namespace

std::string Guidance(const std::string& topic) {
    for (const auto& card : kCards) {
        if (topic == card.topic) {
            return std::string(card.text) + " (Nguồn: " + card.source +
                   ". Đây là gợi ý tự chăm sóc, không thay thế bác sĩ hay chuyên gia.)";
        }
    }
    return "Không có tài liệu đã kiểm chứng cho chủ đề này. Hãy nói thật là chưa có, đừng tự bịa.";
}

std::string GuidanceTopics() {
    std::string topics;
    for (const auto& card : kCards) {
        topics += std::string(topics.empty() ? "" : ", ") + "`" + card.topic + "`";
    }
    return topics;
}

size_t GuidanceCount() { return std::size(kCards); }

}  // namespace care
