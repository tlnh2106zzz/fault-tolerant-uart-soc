#include <stdio.h>
#include <stdint.h>
#include "system.h"
#include "io.h"
#include "unistd.h"

// Địa chỉ nền của IP UART trong Qsys (0x00011040)
#ifndef UART_AVALON_32_BIT_IP_0_BASE
#define UART_BASE 0x00011040
#else
#define UART_BASE UART_AVALON_32_BIT_IP_0_BASE
#endif

// Bản đồ 6 thanh ghi CSR (Offset theo byte)
#define REG_DATA        0x00
#define REG_STATUS      0x04
#define REG_CONTROL     0x08
#define REG_BAUD        0x0C
#define REG_ERR_CNT     0x10
#define REG_ERR_INJ     0x14

// Mặt nạ bit thanh ghi STATUS
#define STAT_TX_BUSY    (1 << 0)
#define STAT_RX_READY   (1 << 1)
#define STAT_SEC_FLAG   (1 << 2)
#define STAT_DED_FLAG   (1 << 3)
#define STAT_FRAME_ERR  (1 << 4)

void run_uart_test(const char* title, uint32_t tx_data, uint32_t err_inj_mask) {
    uint32_t status, rx_data, err_cnt;

    printf("\n--------------------------------------------------\n");
    printf("[TEST] %s\n", title);

    // 1. Xóa sạch các cờ trạng thái cũ (Cơ chế Write-1-to-Clear)
    IOWR_32DIRECT(UART_BASE, REG_STATUS, 0x1E);

    // 2. Cài đặt tiêm lỗi phần cứng (ERR_INJ_REG)
    IOWR_32DIRECT(UART_BASE, REG_ERR_INJ, err_inj_mask);

    // 3. Ghi dữ liệu 32-bit để kích hoạt truyền
    IOWR_32DIRECT(UART_BASE, REG_DATA, tx_data);

    // 4. Chờ bộ thu nhận xong gói 52-bit (RX_READY == 1)
    while ((IORD_32DIRECT(UART_BASE, REG_STATUS) & STAT_RX_READY) == 0);

    // 5. Đọc kết quả giải mã, cờ trạng thái và bộ đếm lỗi
    rx_data = IORD_32DIRECT(UART_BASE, REG_DATA);
    status  = IORD_32DIRECT(UART_BASE, REG_STATUS);
    err_cnt = IORD_32DIRECT(UART_BASE, REG_ERR_CNT);

    printf("  -> Gui di    : 0x%08X\n", (unsigned int)tx_data);
    printf("  -> Thu duoc  : 0x%08X %s\n", (unsigned int)rx_data,
           (tx_data == rx_data) ? "[KHOP 100%]" : "[SAI LECH]");
    printf("  -> Co loi    : SEC=%d | DED=%d | FRAME_ERR=%d\n",
           (status & STAT_SEC_FLAG) ? 1 : 0,
           (status & STAT_DED_FLAG) ? 1 : 0,
           (status & STAT_FRAME_ERR) ? 1 : 0);
    printf("  -> Tich luy  : Tong loi don da sua (SEC_CNT) = %u\n",
           (unsigned int)(err_cnt & 0xFFFF));
}

int main() {
    printf("=== BAT DAU KIEM THU FAULT-TOLERANT 32-BIT UART IP TREN KIT DE2 ===\n");

    // Cấu hình tốc độ Baud 115200 bps tại 50 MHz: 50,000,000 / (16 * 115200) - 1 = 26
    IOWR_32DIRECT(UART_BASE, REG_BAUD, 26);

    // Bật chế độ Internal Loopback (bit 4 = 1) để tự nối vòng TX -> RX bên trong chip
    IOWR_32DIRECT(UART_BASE, REG_CONTROL, (1 << 4));

    // Case 1: Truyền sạch không lỗi
    run_uart_test("Case 1: Truyen sach 32-bit (Khong nhieu)", 0x12345678, 0x00000000);
    usleep(500000);

    // Case 2: Tiêm lỗi đơn 1-bit tại vị trí bit 20 (Mask = 0x1, Pos = 0x14)
    run_uart_test("Case 2: Tiem loi don 1-bit (Bit 20)", 0xAABBCCDD, 0x00000114);
    usleep(500000);

    // Case 3: Tiêm nhiễu chùm 4-bit thẳng cột (Bit 8..11, Mask = 0xF, Pos = 0x08)
    run_uart_test("Case 3: Nhieu chum 4-bit thang cot (Bit 8..11)", 0xDEADBEEF, 0x00000F08);
    usleep(500000);

    // Case 4: Tiêm nhiễu chùm 4-bit lệch biên cột (Bit 10..13, Mask = 0xF, Pos = 0x0A)
    run_uart_test("Case 4: Nhieu chum 4-bit lech bien cot (Bit 10..13)", 0xCAFEBABE, 0x00000F0A);

    printf("\n=== HOAN THANH KIEM THU PHAN CUNG THANH CONG ===\n");
    return 0;
}
