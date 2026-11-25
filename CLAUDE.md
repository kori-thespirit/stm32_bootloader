# Build dự án
Sử dụng script `cmake_build_utility.sh` để build chương trình
```bash
# Root path is stm32_bootloader
cmake_build_utility.sh F1/bootloader
cmake_build_utility.sh F1/BlinkLED
cmake_build_utility.sh F4/F446RET/Use_UART_STlinkv21

# Expected output: .elf file at folder <project-path>/build/

```
MCU sử dụng:
- F1: STM32F103C8T6 thuộc thư mục `F1`
- F4: thuộc thư mục `F4`
    - Các dự án của Board Nucleo STM32F446RET thuộc thư mục `F446RET`
    - STM32F401CEU6 thuộc thư mục `F401CEU`
# Nạp chương trình thực thi
Chạy lệnh:
```bash
STM32_Programmer_CLI -c port=SWD freq=4000 -w <project-path>/build/<project-name>.elf <flash-address> -v -rst
# Example: STM32_Programmer_CLI -c port=SWD freq=4000 -w F4/F446RET/Use_UART_STlinkv21/build/Use_UART_STlinkv21.elf 0x08000000 -v -rst
```

# Context: 

- Đọc file `CLAUDE.md` trong từng thư mục dự án (nếu có)
- Board hiện tại có thể sử dụng là `Nucleo STM32F446RET`
- Chỉ tạo file/folder chứa nội dung trong `<project-path>/Core`
- Chỉ đọc file `<project-path>/CMakeLists.txt` và file trong thư mục `<project-path>/Core`
- Khi cần cấu hình ngoại vi mới, không tự ý sửa file liên quan cấu hình mà phải hỏi người dùng trước và hướng dẫn các bước sinh code bằng `STM32CubeMX`
- Có thể chỉnh sửa `<project-path>/CMakeLists.txt`
- Có thể chỉnh sửa file linker `.ld`

# Thao tác git

- Tạo nhánh mới theo mẫu: `git checkout -b <mcu>-<action>-<target>`
    - mcu: `f103c8`, `f446ret`, `f401ceu`
    - action: `feat`, `test`, `fix`, `build`, `ci`, `refactor`. Các action khác cần hỏi người dùng
    - target: Mục tiêu cần thực hiện trong nhánh này, nếu ghép từ thì phân cách bằng `_`, ví dụ `uart_bootloader`

    Thực hiện checkout từ nhánh `dev`: `git checkout dev`

    Ví dụ:
    ```bash
    git checkout dev
    # Ex1
    git checkout -b f446ret-feat-bootloader
    # Ex2
    git checkout -b f103c8-test-dfu
    # Ex2
    git checkout -b f401ceu-feat-uart_bootloader
    ```

- Mỗi khi checkout sang nhánh đã tồn tại, thực hiện đồng bộ `CLAUDE.md` bằng lệnh:
    ```
    git checkout dev ~/claude_workspace/stm32_bootloader/CLAUDE.md
    ```
- Kiểm tra `git status` và `git branch` trước khi thêm nội dung chỉnh sửa vào git cache bằng lệnh `git add` hoặc dùng `git commit`
- Khi gặp conflict hoặc không thể checkout sang nhánh mới cần hỏi người dùng

Thực hiện commit:

1. Tuân thủ theo [Conventional commits](https://www.conventionalcommits.org/en/v1.0.0/)
2. Tạo tag version cho type, những type không liệt kê thì không đánh version:
    - patch(`fix`): Tăng patch version cho mỗi commit mà không cần hỏi người dùng.
    - major(`feat!, BREAKING CHANGE`): cần hỏi người dùng
    - minor(`feat`): cần hỏi người dùng


