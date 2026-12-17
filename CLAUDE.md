# Context: 

- Đọc file `CLAUDE.md` trong từng thư mục dự án (nếu có)
- Board hiện tại có thể sử dụng là `Nucleo STM32F446RET`
- Các yêu cầu nếu thử nghiệm không thành công quá 3 lần thì ngưng lại và đề xuất hướng giải quyết(unit design solution), hướng tiếp cận thiết kế(architecture design solution) với người dùng
- Link github: [stm32_bootloader](https://github.com/kori-thespirit/stm32_bootloader)

## Build dự án
Sử dụng script `cmake_build_utility.sh` để build chương trình
Ví dụ:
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
## Nạp chương trình thực thi
Chạy lệnh:
```bash
STM32_Programmer_CLI -c port=SWD freq=4000 -w <project-path>/build/<project-name>.elf <flash-address> -v -rst
# Example: STM32_Programmer_CLI -c port=SWD freq=4000 -w F4/F446RET/Use_UART_STlinkv21/build/Use_UART_STlinkv21.elf 0x08000000 -v -rst
```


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
    git checkout -b f103c8t6-test-dfu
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

# Quyền đọc ghi

- Khi cần cấu hình ngoại vi mới, không tự ý sửa file liên quan cấu hình mà phải hỏi người dùng trước và hướng dẫn các bước sinh code bằng `STM32CubeMX`
- Có thể chỉnh sửa file linker `*.ld`
- Tạo, chỉnh sửa file/folder(artifacts) trong `<project-path>/Core`(Áp dụng tên nhánh git có action: `feat, patch` - theo mục `# Thao tác git`)
- Tạo, chỉnh sửa file/folder(artifacts) trong `<project-path>/test`(Áp dụng tên nhánh git có action: `test, patch` - theo mục `# Thao tác git`)
- Có thể chỉnh sửa `<project-path>/CMakeLists.txt`(Áp dụng tên nhánh git có action: `build, patch` - theo mục `# Thao tác git`)
- Các file khác mặc định không sửa
- Tên nhánh git có action khác `feat, test, build` hỏi ý người dùng trước khi chỉnh sửa


# Quy trình phát triển tính năng phần mềm mới

1. Viết bản nháp kế hoạch 
    - Liệt kê các thành phần tham gia cần thiết (ví dụ ngoại vi UART, CRC, flash...), mục đích sử dụng trong hệ thống
    - Đưa ra thứ tự các bước cần triển khai
    - Ghi chú các cấu hình, môi trường cần thiết để thoả mãn yêu cầu (ví dụ cấu hình clock, ngắt, bật tắt ngoại vi ...)
    - Không viết code, chỉ cung cấp thông tin cho người dùng
    - Đề xuất model phù hợp để thực hiện công việc này

2. Triển khai code unit test tại tên nhánh `<mcu>-test-<target>`
3. Triển khai tính năng cần phát triển tại tên nhánh `<mcu>-feat-<target>`
4. Viết tài liệu hướng dẫn sử dụng `README.md`

Nội dung chi tiết nằm ở mục con bên dưới

## Các bước cần thiết thực hiện yêu cầu 

### Yêu cầu: Viết unit test

**Mục đích**: Viết chương trình kiểm tra độc lập các thành phần tham gia

**Các bước thực hiện**:
1. Tạo nhánh feature(action `feat` - `<mcu>-feat-<target>`) từ nhánh `dev` tuân theo mục `# Thao tác git`
    ```
    git checkout dev

    # If feature branch has not been created
    git checkout -b f446ret-feat-bootloader
    # If feature branch has already existed
    git checkout f446ret-feat-bootloader
    ```
2. Checkout sang nhánh feature vừa tạo và tạo nhánh test(action `test` - `<mcu>-test-<target>`) tuân theo mục `# Thao tác git`

    Ví dụ:
    ```bash
    # On f446ret-feat-bootloader branch, not dev branch
    git checkout -b f446ret-test-bootloader

    # Example commit on branch f446ret-test-bootloader
    cd <project-path>
    git add test
    git commit -m "test(): Update test case abc, add new unit test"
    ```

3. Tạo thư mục `<project-path>/test/unit_test` 
4. Tạo các thư mục con phục vụ cho từng unit-test và thêm artifact vào đây, đặt tên `ut_<target>`

    Ví dụ cây thư mục mong muốn cho unit-test `bootloader` và `uart`:
    ```
    <project-path>
    ├── cmake/
    ├── CMakeLists.txt
    ├── CMakePresets.json
    ├── *.s
    ├── *.ld
    ├── *.ioc
    ├── Core
    ├── Drivers
    └── test
        └── unit_test
            ├── CMakeLists.txt
            ├── ut_bootloader
            │   ├── CMakeLists.txt
            │   ├── patch
            │   └── README.md
            └── ut_uart
                ├── CMakeLists.txt
                ├── patch
                └── README.md

    ```
    Script mẫu:
    ```bash
    cd $1 # Jump to project-path
    mkdir -p test/unit_test && cd test/unit_test
    touch CMakeLists.txt
    mkdir -p ut_bootloader && \
    touch ut_bootloader/CMakeLists.txt && \
    touch ut_bootloader/README.md && \
    touch ut_bootloader/test_main.c
    touch ut_bootloader/test_data.c # optional
    touch ut_bootloader/test_config.c # optional
    mkdir -p patch
    cp -r ut_bootloader ut_uart
    ```
5. Nếu cần chỉnh sửa bên ngoài thư mục `<project-path>/test`, tạo file `.patch` bên trong thư mục `<project-path>/test/unit_test/ut_<target>/patch`
6. Chỉnh sửa Root `CMakeLists.txt` để tìm tới `<project-path>/test/unit_test/CMakeLists.txt`

    Ví dụ:
    ```bash
    add_subdirectory(test/unit_test/CMakeLists.txt)
    ```
7. Tạo file `root_cmakelists.patch` trong thư mục `test/unit_test/ut_<target>/patch`
8. Viết commit với type là `test`
    ```
    # Example commit on branch f446ret-test-bootloader
    cd <project-path>
    git add test
    git commit -m "test(): Update test case abc, add new unit test"
    ```

> **QUAN TRỌNG**: Chỉ được phép commit nội dung trong thư mục `<project-path>/test`, thuộc loại commit convention là `test`
>
> Từng target unit-test phải build độc lập với `<project-path>/Core`
{.is-warning}


#### Cấu hình Unit Test CMakeLists
Mục này dùng để thao tác file `test/unit_test/CMakeLists.txt`
- Mặc định không cấu hình build unit-test. Để cấu hình build cho unit-test, sử dụng macro `UT_ENABLED`
- Cấu hình CMake cho phép từng unit-test được lựa chọn để build 
- Cho phép người dùng thay đổi nội dung file `test/unit_test/CMakeLists.txt` thủ công để lựa chọn unit-test
- Cho phép người dùng ghi đè unit-test muốn build bằng commandline

    Ví dụ mong muốn ghi đè build cho `test/unit_test/ut_bootloader` với macro `UT_BOOTLOADER`:
    ```
    cd <project-path>
    cmake -S . -B build -DUT_ENABLED -DUT_BOOTLOADER && cmake --build build
    ```

    Ví dụ mong muốn ghi đè build cho `test/unit_test/ut_uart` với macro `UT_UART`:
    ```
    cd <project-path>
    cmake -S . -B build -DUT_ENABLED -DUT_UART && cmake --build build
    ```

### Yêu cầu: Phát triển tính năng
Work-in-progress

### Yêu cầu: Viết README.md
- Giới thiệu tổng quan dự án bao gồm: mô tả, mục đích sử dụng
- Hướng dẫn build chương trình
- Viết hướng dẫn Markdown (ví dụ `test_<target>.md`) trong thư mục `test` bao gồm:
    - Mục đích test
    - Hướng dẫn cấu hình
    - Hướng dẫn build và nạp chương trình
    - Kết quả mong muốn cần đạt
    - Ghi chú, lưu ý (nếu có)
- Tạo link markdown tới hướng dẫn `test_<target>.md` (ví dụ `[test_uart](test/test_uart/test_uart.md)`)
