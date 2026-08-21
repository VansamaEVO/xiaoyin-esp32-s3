#pragma once // 防止头文件被重复包含

#include "mcp_server.h"
#include <esp_log.h>
#include "driver/uart.h"
#include "driver/gpio.h"
#include <string>

#define TAG "STM32通信"
// 假设你使用 GPIO 4 作为 TX，GPIO 5 作为 RX
#define TXD_PIN (GPIO_NUM_4)
#define RXD_PIN (GPIO_NUM_5)
#define UART_PORT_NUM UART_NUM_1
#define BUF_SIZE (1024)

void InitializeSTM32UART() {
    uart_config_t uart_config = {
        .baud_rate = 115200, // 和 STM32 保持一致
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    // 配置 UART 参数
    ESP_ERROR_CHECK(uart_param_config(UART_PORT_NUM, &uart_config));
    
    // 设置 UART 引脚
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT_NUM, TXD_PIN, RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    
    // 安装 UART 驱动，分配内部缓存
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT_NUM, BUF_SIZE * 2, 0, 0, NULL, 0));
}


class STM32Controller {
private:
    uart_port_t uart_num_;

    // 辅助函数：通过串口发送字符串
    void SendCommandToSTM32(const std::string& cmd_json) {
        uart_write_bytes(uart_num_, cmd_json.c_str(), cmd_json.length());
        ESP_LOGI(TAG, "已向 STM32 发送: %s", cmd_json.c_str());
    }

public:
    explicit STM32Controller(uart_port_t uart_num) : uart_num_(uart_num) {
        auto& server = McpServer::GetInstance();

        // 注册 MCP 工具：控制热敏打印机打印文字
        server.AddTool("打印机.打印文本", "让连接的打印机打印指定的文本内容",
            // 定义工具需要的参数：需要打印的文本
            PropertyList({Property("text", kPropertyTypeString, "需要打印的具体文本内容，保持简洁")}),
            [this](const PropertyList& args) {
                // 获取 AI 传过来的文本参数
                std::string text_to_print = "";
                auto it = args.find("text");
                if (it != args.end()) {
                    text_to_print = it->value<std::string>();
                }

                // 组装成你要的 JSON 格式 (注意转义引号)
                // {"cmd": "print", "content": "AI给出的答案..."}\n
                std::string json_cmd = "{\"cmd\": \"print\", \"content\": \"" + text_to_print + "\"}\n";
                
                // 通过串口发给 STM32
                SendCommandToSTM32(json_cmd);
                
                return true; // 告诉小智指令下发成功
            });

        // 你还可以注册更多的工具，比如控制界面的工具
        server.AddTool("界面.弹出提示", "在主控屏幕上弹出一个提示框",
            PropertyList({Property("message", kPropertyTypeString, "提示框要显示的文字")}),
            [this](const PropertyList& args) {
                 std::string msg = "";
                 auto it = args.find("message");
                 if (it != args.end()) msg = it->value<std::string>();
                 
                 std::string json_cmd = "{\"cmd\": \"ui_alert\", \"message\": \"" + msg + "\"}\n";
                 SendCommandToSTM32(json_cmd);
                 return true;
            });
    }
};