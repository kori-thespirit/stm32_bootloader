# Build dự án
Sử dụng script `cmake_build_utility.sh` để build chương trình
```
# Root path is stm32_bootloader
cmake_build_utility.sh F1/bootloader
cmake_build_utility.sh F1/BlinkLED
cmake_build_utility.sh F4/F446RET/Use_UART_STlinkv21
```
MCU sử dụng:
- F1: STM32F103C8T6 thuộc thư mục `F1`
- F4: thuộc thư mục `F4`
    - Các dự án của Board Nucleo STM32F446RET thuộc thư mục `F446RET`
    - STM32F401CEU6 thuộc thư mục `F401CEU`
# Nạp chương trình thực thi
Chạy lệnh:
```
STM32_Programmer_CLI -c port=SWD freq=4000 -w <project-path>/build/<project-name>.elf 0x08000000 -v -rst
```
Ví dụ:
```
STM32_Programmer_CLI -c port=SWD freq=4000 -w F4/F446RET/Use_UART_STlinkv21/build/Use_UART_STlinkv21.elf 0x08000000 -v -rst
```
Context: 
- Board hiện tại có thể sử dụng là `Nucleo STM32F446RET`
- Chỉ tạo file/folder chứa nội dung trong `<project-path>/Core`
- Khi thêm cấu hình ngoại vi mới, phải hỏi ý người dùng trước và hướng dẫn người dùng gen code bằng `STM32CubeMX`
- Có thể chỉnh sửa `<project-path>/CMakeLists.txt`


