#pragma once
#define _CRT_SECURE_NO_WARNINGS
#include <atomic>
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <sstream>
#include <winsock.h>
#pragma comment(lib, "ws2_32.lib")

class DHZBOX {
    //client_tx tx;							//发送的内容
    //client_tx rx;							//接收的内容
    //soft_mouse_t    softmouse;				//软件鼠标数据
    //SOCKADDR_IN addrSrv;
public:
    DHZBOX()
        : RECEIVER_FLAG(false), LEFTSTATE(0), RIGHTSTATE(0), MIDDLESTATE(0), SIDE1STATE(0), SIDE2STATE(0), KEYSTATE("") {
        // 不做任何初始化
    }
    bool connection_success = false;// 是否连接成功
    bool init(const std::string& ip, int port, int random) {
        this->IP = ip;
        this->PORT = port;
        this->RANDOM = random;

        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "WSAStartup failed" << std::endl;
            return false;
        }

        // 创建可复用的 UDP socket
        sock = socket(AF_INET, SOCK_DGRAM, 0);
        if (sock == INVALID_SOCKET) {
            std::cerr << "Socket creation failed\n";
            WSACleanup();
            return false;
        }

        DWORD timeout = 50;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(PORT);
        server_addr.sin_addr.s_addr = inet_addr(IP.c_str());

        std::string test_message = encrypt_string("move(0,0)");
        if (udp_sender(test_message)) {
            connection_success = true;
            return true;
        }
        else {
            closesocket(sock);
            sock = INVALID_SOCKET;
            WSACleanup();
            return false;
        }
    }

    ~DHZBOX() {
        if (sock != INVALID_SOCKET) {
            closesocket(sock);
            sock = INVALID_SOCKET;
        }
        WSACleanup();
    }

private:
    std::string IP;
    int PORT;
    int RANDOM;
    bool RECEIVER_FLAG;
    SOCKET sock = INVALID_SOCKET;
    sockaddr_in server_addr{};
    std::atomic<int> m_recvBind{0};


    int LEFTSTATE, RIGHTSTATE, MIDDLESTATE, SIDE1STATE, SIDE2STATE;
    std::string KEYSTATE;

    // 加密字符串
    std::string encrypt_string(const std::string& str) {
        std::string encrypted;
        encrypted.reserve(str.size());
        for (unsigned char ch : str) {
            if ('a' <= ch && ch <= 'z') {
                encrypted += ((ch - 'a' + RANDOM) % 26 + 'a');
            }
            else if ('A' <= ch && ch <= 'Z') {
                encrypted += ((ch - 'A' + RANDOM) % 26 + 'A');
            }
            else {
                encrypted += ch;
            }
        }
        return encrypted;
    }


    int udp_sender(const std::string& message) {
        if (sock == INVALID_SOCKET) return 0;

        int result = sendto(sock, message.c_str(), (int)message.size(), 0,
            (sockaddr*)&server_addr, sizeof(server_addr));
        if (result == SOCKET_ERROR) {
            return 0; // 发送失败
        }

        // 不等待服务器回应，直接返回成功
        return 1;
    }

    // UDP 接收线程
    void udp_receiver(int port) {
        m_recvBind.store(0, std::memory_order_relaxed);
        SOCKET SCOK_receiver = socket(AF_INET, SOCK_DGRAM, 0);
        if (SCOK_receiver == INVALID_SOCKET) {
            std::cerr << "Receiver socket creation failed" << std::endl;
            m_recvBind.store(-1, std::memory_order_relaxed);
            return;
        }

        sockaddr_in recv_addr;
        recv_addr.sin_family = AF_INET;
        recv_addr.sin_port = htons(port);
        recv_addr.sin_addr.s_addr = INADDR_ANY;

        if (bind(SCOK_receiver, (sockaddr*)&recv_addr, sizeof(recv_addr)) == SOCKET_ERROR) {
            std::cerr << "Binding failed" << std::endl;
            m_recvBind.store(-1, std::memory_order_relaxed);
            closesocket(SCOK_receiver);
            return;
        }

        m_recvBind.store(1, std::memory_order_relaxed);
        while (RECEIVER_FLAG) {
            char buffer[1024];
            sockaddr_in sender_addr;
            int sender_len = sizeof(sender_addr);
            int result = recvfrom(SCOK_receiver, buffer, sizeof(buffer), 0, (sockaddr*)&sender_addr, &sender_len);
            if (result == SOCKET_ERROR) {
                std::cerr << "Receive failed" << std::endl;
                continue;
            }

            buffer[result] = '\0';
            std::string msg(buffer);
            //std::cout << "Received data: " << msg << std::endl;

            // 处理鼠标状态
            std::stringstream ss(msg);
            std::string temp;
            try {
                std::getline(ss, temp, '|'); LEFTSTATE = std::stoi(temp);
                std::getline(ss, temp, '|'); MIDDLESTATE = std::stoi(temp);
                std::getline(ss, temp, '|'); RIGHTSTATE = std::stoi(temp);
                std::getline(ss, temp, '|'); SIDE1STATE = std::stoi(temp);
                std::getline(ss, temp, '|'); SIDE2STATE = std::stoi(temp);
                std::getline(ss, temp, '|'); KEYSTATE = temp;
            }
            catch (...) {
                LEFTSTATE = RIGHTSTATE = MIDDLESTATE = SIDE1STATE = SIDE2STATE = 0;
                KEYSTATE = "";
            }
        }

        closesocket(SCOK_receiver);
        m_recvBind.store(0, std::memory_order_relaxed);
    }


public:


    void move(int x, int y) {
        std::ostringstream oss;
        oss << "move(" << x << "," << y << ")";
        udp_sender(encrypt_string(oss.str()));
    }



    void left(int state) {
        std::string cmd = encrypt_string("left(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void right(int state) {
        std::string cmd = encrypt_string("right(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }


    void middle(int state) {
        std::string cmd = encrypt_string("middle(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void wheel(int state) {
        std::string cmd = encrypt_string("wheel(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void mouse(int button, int x, int y, int w) {
        std::string cmd = encrypt_string("mouse(" + std::to_string(button) + "," + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(w) + ")");
        udp_sender(cmd);
    }

    void monitor(int port) {
        if (port == 0) {
            std::string cmd = encrypt_string("monitor(0)");
            udp_sender(cmd);
            RECEIVER_FLAG = false;
            m_recvBind.store(0, std::memory_order_relaxed);
        }
        else {
            m_recvBind.store(0, std::memory_order_relaxed);
            std::string cmd = encrypt_string("monitor(" + std::to_string(port) + ")");
            udp_sender(cmd);
            RECEIVER_FLAG = true;
            std::thread receiver(&DHZBOX::udp_receiver, this, port);
            receiver.detach();
        }
    }

    void KeyDown(std::string KEY)
    {
        std::string cmd = encrypt_string("keydown(" + KEY + ")");
        udp_sender(cmd);
    }

    void KeyUp(std::string KEY)
    {
        std::string cmd = encrypt_string("keyup(" + KEY + ")");
        udp_sender(cmd);
    }

    bool isdown_left() { return LEFTSTATE; }
    bool isdown_middle() { return MIDDLESTATE; }
    bool isdown_right() { return RIGHTSTATE; }
    bool isdown_side1() { return SIDE1STATE; }
    bool isdown_side2() { return SIDE2STATE; }
    std::string isdown() { return KEYSTATE; }

    /// 键鼠回传监听线程：0 未就绪/未启动，1 bind 成功，-1 socket 创建或 bind 失败。
    int getMonitorReceiverBindStatus() const { return m_recvBind.load(std::memory_order_relaxed); }

    void mask_left(int state) {
        std::string cmd = encrypt_string("mask_left(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void mask_right(int state) {
        std::string cmd = encrypt_string("mask_right(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void mask_middle(int state) {
        std::string cmd = encrypt_string("mask_middle(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void mask_side1(int state) {
        std::string cmd = encrypt_string("mask_side1(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void mask_side2(int state) {
        std::string cmd = encrypt_string("mask_side2(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void mask_x(int state) {
        std::string cmd = encrypt_string("mask_x(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void mask_y(int state) {
        std::string cmd = encrypt_string("mask_y(" + std::to_string(state) + ")");
        udp_sender(cmd);
    }

    void dismask_keyboard(const std::string& key) {
        std::string cmd = encrypt_string("dismask_keyboard(" + key + ")");
        udp_sender(cmd);
    }
};
