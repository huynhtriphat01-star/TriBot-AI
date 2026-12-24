# TriCare: an toàn và quyền riêng tư

Cập nhật 24/12/2026. TriCare hỗ trợ tự chăm sóc hằng ngày. Nó không phải bác sĩ, không chẩn đoán, không điều trị, và chưa có nghiên cứu nào chứng minh nó làm giảm căng thẳng.

## Khi người dùng nói về tự hại hoặc nguy hiểm

Có hai lớp:

1. **Trợ lý trên máy chủ** (lớp chính) hiểu câu nói và gọi công cụ `self.care.get_help_numbers`. Lớp này phụ thuộc mô hình ngôn ngữ của xiaozhi.me. **Chưa được kiểm thử.**
2. **Danh sách cụm từ trên chip** (lớp phụ, `care_safety.cc`) tắt nhạc và hiện số hỗ trợ trên màn hình trong 10 phút, không cần máy chủ trả lời. Vẫn cần máy chủ nhận dạng giọng nói.

Lớp phụ bỏ sót nhiều. Trên câu chưa từng thấy, nó nhận ra 7/20 ở lần đầu và 5/20 ở lần hai. Sau mỗi lần, các mẫu bị sót đã được thêm vào, nên điểm hiện tại (39/40) không nói lên khả năng với câu mới. Trên 45 câu vô hại không có báo nhầm. Tất cả câu đều do người viết mã soạn, chưa có chuyên gia tâm lý xem xét.

| Dịch vụ | Số | Giờ | Kiểm tra |
|---|---|---|---|
| Cấp cứu | 115 | 24/7 | 24/12/2026 |
| Đường dây nóng Ngày Mai | 096 306 1414 | 13:00-20:30, thứ Tư đến Chủ nhật | [trang của dự án](https://duongdaynongngaymai.vn/hotline/), 24/12/2026 |
| Tổng đài quốc gia bảo vệ trẻ em | 111 | 24/7 | 24/12/2026 |

Phải kiểm tra lại các số này trước mỗi lần phát hành.

## Dữ liệu

| Dữ liệu | Ở đâu | Mặc định |
|---|---|---|
| Giọng nói, nội dung trò chuyện | Gửi lên máy chủ trợ lý xiaozhi.me | Bắt buộc để robot trả lời |
| Âm thanh thô | Robot không lưu | - |
| Phân tích cảm xúc từ giọng nói | Không có | - |
| Ghi nhớ về người dùng | Phân vùng `user` trên robot | Bật; từ chối mật khẩu, mã OTP, số thẻ, số giấy tờ |
| Chuyện sức khỏe, nhật ký tâm trạng | Phân vùng `user` trên robot | **Tắt**, chỉ bật khi người dùng đồng ý; tắt đi là xóa nhật ký |

Khi trợ lý tra ghi nhớ hoặc nhật ký để trả lời, phần được tra sẽ đi qua máy chủ trợ lý. Dữ liệu trên robot chưa được mã hóa: người cầm board có thể đọc ra. Mã hóa cần thay đổi eFuse nên chưa làm.

Câu nói kích hoạt cảnh báo không được TriCare ghi lại.

## Không tạo sự phụ thuộc

Robot trước đây có tâm trạng "hơi nhớ bạn" và đếm số ngày trò chuyện liên tiếp. Cả hai đã được bỏ vì dễ gây cảm giác tội lỗi khi ngừng dùng.

## Nguồn kiến thức

Các thẻ trong `care_knowledge.cc` được viết lại bằng tiếng Việt từ trang NHS: [Stress](https://www.nhs.uk/mental-health/feelings-symptoms-behaviours/feelings-and-symptoms/stress/), [10 stress busters](https://www.nhs.uk/mental-health/self-help/guides-tools-and-activities/tips-to-reduce-stress/), [Breathing exercises](https://www.nhs.uk/mental-health/self-help/guides-tools-and-activities/breathing-exercises-for-stress/), [Reframing unhelpful thoughts](https://www.nhs.uk/every-mind-matters/mental-wellbeing-tips/self-help-cbt-techniques/reframing-unhelpful-thoughts/), và [5-4-3-2-1 Grounding](https://www.hey.nhs.uk/patient-leaflet/5-4-3-2-1-grounding-technique) của Hull University Teaching Hospitals. Contains public sector information licensed under the [Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).

Trang grounding thuộc một bệnh viện riêng, điều khoản sử dụng của trang đó chưa được kiểm tra; robot chỉ nêu lại các bước bằng lời của mình. Chưa có thẻ về giấc ngủ vì chưa đọc được trang nguồn.
