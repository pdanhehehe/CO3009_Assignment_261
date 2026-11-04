# Kết quả test phần cứng — Step 3

- Ngày test: 04/11/2026
- Nhánh / commit chứa code test: `dev` /
- Code test: `Core/Src/main.c`, các khối USER CODE `PV`, `2`, `3`
- Board: LOTUS-F103 + shield Grove; công tắc `3V3_VCC_5V` của shield ở **3V3**
- Kết nối: đèn 1 ở khe D3–D4, đèn 2 ở khe D5–D6, nút 1 ở khe D7–D8, nút 2 ở khe D9–D10, DHT20 ở khe I2C ngoài cùng bên phải; chưa có LCD

## 1. Nạp chương trình

Thông tin chip đọc từ Console (ST-LINK GDB server) khi Debug:

- Device ID: 0x410
- Device name: STM32F101/F102/F103 Medium-density
- Flash size: 128 KBytes
- Voltage: 3.22 V

Kiểm tra:

- [x] LED1 (PA5) nháy; đèn D13 trên shield nháy cùng nhịp với LED1
- [x] Nạp lại 3 lần liên tiếp (Run) không lỗi
- [x] Rút rồi cắm lại USB, chương trình vẫn chạy: LED1 và D13 nháy, hai module đèn đổi trạng thái như trước

LED2 (PC9) tắt suốt thời gian chạy. Đây là kết quả đúng, vì code test giữ PC9 ở mức 0. LED2 sẽ được kiểm tra ở Step 4 (task nháy PC9 của đề).

## 2. Module đèn (H4, H5)

A là chân số nhỏ hơn trong khe (D3, D5), B là chân còn lại (D4, D6).

| combo | A | B | Đèn 1 (D3–D4) | Đèn 2 (D5–D6) |
|---|---|---|---|---|
| 0 | 0 | 0 | Tắt | Tắt |
| 1 | 0 | 1 | Vàng | Vàng |
| 2 | 1 | 0 | Xanh | Xanh |
| 3 | 1 | 1 | Đỏ | Đỏ |


## 3. Nút nhấn (H6, H7)

Ghi theo dạng `thả / nhấn`. Cột "Phím" ghi nhãn vị trí phím in trên mạch module (CRW1, CRW2).

| Nút | Chân | Phím | No pull | Pull-up | Pull-down | Có điện trở kéo trên module? (H7) | Mức khi nhấn (H6) |
|---|---|---|---|---|---|---|---|
| BTN_1 (D7) | PA8 | CRW1, module khe D7–D8 | 1 / 0 | không chạy | 1 / 0 | Có, kéo lên | 0 |
| BTN_2 (D8) | PA9 | CRW2, module khe D7–D8 | 1 / 0 | không chạy | 1 / 0 | Có, kéo lên | 0 |
| BTN_3 (D9) | PC7 | CRW1, module khe D9–D10 | 1 / 0 | không chạy | 1 / 0 | Có, kéo lên | 0 |
| BTN_4 (D10) | PB6 | CRW2, module khe D9–D10 | 1 / 0 | không chạy | 1 / 0 | Có, kéo lên | 0 |
| BTN_USER | PC13 | USER (trên board) | 1 / 0 | không chạy | 1 / 0 | Có, kéo lên (trên board) | 0 |

Cách đo: ở lần No pull, cả 5 nút cùng có mức lúc thả là 1 và đều đổi về 0 khi nhấn, nên chỉ chạy thêm một lần với Pull-down (ngược chiều mức lúc thả). Trước khi đọc kết quả, đã kiểm tra `main.c` (hàm `MX_GPIO_Init`): cả 5 chân nút đều là `GPIO_PULLDOWN`.

Kết luận H7: khi bật kéo xuống trong chip, mức lúc thả vẫn là 1. Vậy điện trở kéo lên bên ngoài (trên module nút, và trên board với nút USER) mạnh hơn điện trở kéo xuống trong chip (khoảng 40 kΩ) và quyết định mức đọc được.

Chế độ kéo chốt trong `.ioc` cho 5 chân nút: No pull

## 4. I2C (H8)

- `i2c_count` = 1
- `i2c_found[0]` = 0x38 (Live Expressions hiện `56 '8'`, tức 56 thập phân = 0x38)
- DHT20: 0x38
- LCD: chưa đo (chưa có LCD)

## 5. LCD (H9)

- Chưa đo (chưa có LCD)
- Kích thước: .. cột × .. dòng
- Chip I2C ở mặt sau:

## 6. Ghi chú

- Board thực tế là LOTUS-F103, khác tên XNUCLEO-F103RB trong đề. Chip xác nhận là STM32F103 loại 128 KB (mục 1). Đèn D13 nháy cùng PA5, khớp bảng chân ở Hình 2 của đề.

## 7. Đối chiếu checklist Step 3 của đề

| Checklist | Kết quả |
|---|---|
| LED PA5 nháy; nạp lại được nhiều lần không lỗi | Đạt (mục 1) |
| Xác định bảng tổ hợp tín hiệu cho cả hai module đèn | Đạt (mục 2) |
| Biết mức logic khi nhấn của 4 nút và nút USER | Đạt: mức 0 (mục 3) |
| Quét I2C thấy 2 thiết bị; ghi địa chỉ DHT20 và LCD | Chưa đạt: mới thấy DHT20 (0x38), chờ có LCD |
