#include "Makcu.cpp"
#include <chrono>
#include <string>
#include <thread>

struct Makcu {
	static Makcu& Get() {
		static Makcu m_pInstance;
		return m_pInstance;
	}
public:
	_com myserial;

	bool MakcuLeft() { return LEFT; }
	bool MakcuRight() { return RIGHT; }
	bool MakcuMiddle() { return MIDDLE; }
	bool MakcuSide1() { return SIDE2; }
	bool MakcuSide2() { return SIDE1; }

    bool MakcuChangeTo4Mbaud(int SerialCom, int SerialPort)
    {
        // Allow callers to open directly at 4Mbaud
        if (SerialPort == 4000000)
        {
            if (!myserial.open(SerialCom, SerialPort)) {
                std::cerr << "[!] Failed to open serial port; verify COM number and baud rate" << std::endl;
                return false;
            }
            std::cout << "[M] Serial port already running at 4M baud" << std::endl;

            return true;
        }
        // Switch device firmware to 4M baud

        char cmd[9] = { (char)0xDE, (char)0xAD, (char)0x05, (char)0x00, (char)0xA5, (char)0x00, (char)0x09, (char)0x3D, (char)0x00 };

        // 1. Open device using its current baud rate
        if (!myserial.open(SerialCom, SerialPort)) {
            std::cerr << "[!] Failed to reopen device at the original baud rate" << std::endl;
            return false;
        }

        int sent = myserial.write(cmd, 9);
        ::Sleep(500);
        std::cout << "[DBG] Command bytes written: " << sent << std::endl;

        if (!myserial.wait_tx_empty(200)) {
            std::cerr << "[!] Timed out waiting for UART TX buffer to drain" << std::endl;
        }
        myserial.close();
        ::Sleep(100);

        if (!myserial.open(SerialCom, 4000000)) {
            std::cerr << "[!] Failed to reopen serial port at 4M baud after switching" << std::endl;
            return false;
        }
        std::cout << "[M] MAKCU connected successfully and is now running at 4M baud" << std::endl;
        return true;
    }
	/*  你的按键 | Makcu target |
	| ---- | ------------ |
		| 左键 | ml           |
		| 中键 | mm           |
		| 右键 | mr           |
		| 侧键1 | ms1          |
		| 侧键2 | ms2 |
	*/
	bool MakcuLock(const char* target, bool state)
	{
		char buff[256];
		std::string cmd = "km.lock_" + std::string(target) +
			"(" + std::to_string(state ? 1 : 0) + ")\r\n";

		sprintf(buff, "%s", cmd.c_str());
		myserial.write(buff,sizeof(buff));
		return true;
	}



	/// 相对移动
	bool MakcuMouseMove(int x, int y) {
		char buff[256];
		std::string MoveCommand = "km.move(" + std::to_string(x) + "," + std::to_string(y) + ")\r\n";
		sprintf(buff, "%s", MoveCommand.c_str());
		myserial.write(buff);
	}
	///模拟人手轨迹移动 ps:第三个参数数字越大，拟合出来的曲线就会越平滑  //有问题 打开不锁Y
	bool MakcuMouseMoveMock(int x, int y, int time) {
		char buff[256];
		std::string MoveCommand = "km.move(" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(time) + ")\r\n";
		sprintf(buff, "%s", MoveCommand.c_str());
		myserial.write(buff);
	}
	/// 绝对移动
	bool MakcuMouseMoveto(int x, int y) {
		char buff[256];
		std::string MoveCommand = "km.move(" + std::to_string(x) + "," + std::to_string(y) + ")\r\n";
		sprintf(buff, "%s", MoveCommand.c_str());

	}

	bool MakcuMouseLeft(int type) {
		char buff[256];
		std::string MoveCommand = "km.left(" + std::to_string(type) + ")\r\n";
		sprintf(buff, "%s", MoveCommand.c_str());
		myserial.write(buff);
	}

	bool MakcuMouseRight(int type) {
		char buff[256];
		std::string MoveCommand = "km.right(" + std::to_string(type) + ")\r\n";
		sprintf(buff, "%s", MoveCommand.c_str());
		myserial.write(buff);
	}

	bool MakcuMouseState(int type) {
		const char* commands[] = {
			"km.left()", "km.right()", "km.middle()",
			"km.ms2()", "km.ms1()"
		};

		if (type < 0 || type > 4) return false;

		// 发送命令
		std::string cmd = std::string(commands[type]) + "\r\n";
		char buff[256];
		snprintf(buff, sizeof(buff), "%s", cmd.c_str()); // 更安全的格式化
		myserial.write(buff);

		char buffer[256] = { 0 };
		DWORD totalRead = 0;
		const DWORD timeout = 200;
		auto start = GetTickCount();

		while ((GetTickCount() - start) < timeout) {
			DWORD bytesRead = myserial.read(buffer + totalRead, sizeof(buffer) - 1 - totalRead);
			if (bytesRead > 0) {
				totalRead += bytesRead;
				buffer[totalRead] = '\0';

				std::string response(buffer);
				size_t cmdPos = response.find(commands[type]);
				if (cmdPos != std::string::npos) {
					size_t valuePos = response.find('\n', cmdPos);
					if (valuePos != std::string::npos && (valuePos + 1) < response.size()) {
						char valueChar = response[valuePos + 1];
						switch (type) {
						case 0: LEFT = (valueChar == '1') ? 1 : 0; break;
						case 1: RIGHT = (valueChar == '1') ? 1 : 0; break;
						case 2: MIDDLE = (valueChar == '1') ? 1 : 0; break;
						case 3: SIDE1 = (valueChar == '1') ? 1 : 0; break;
						case 4: SIDE2 = (valueChar == '1') ? 1 : 0; break;
						}
						return true;
					}
				}
			}
			// 在等待循环中添加小延迟，避免过度占用CPU
			// 特别是在老旧CPU上，给其他线程执行机会
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		return false;
	}


	bool MakcuKeyDown(const char* keyName) {
		char buff[256];
		std::string cmd = "km.down(" + std::string(keyName) + ")\r\n";
		sprintf(buff, "%s", cmd.c_str());
		myserial.write(buff);
		return true;
	}

	bool MakcuKeyUp(const char* keyName) {
		char buff[256];
		std::string cmd = "km.up(" + std::string(keyName) + ")\r\n";
		sprintf(buff, "%s", cmd.c_str());
		myserial.write(buff);
		return true;
	}


private:
	int LEFT, RIGHT, MIDDLE, SIDE1, SIDE2;

};