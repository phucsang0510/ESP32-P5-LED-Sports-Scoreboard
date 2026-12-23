#include <ArduinoJson.h>
#include <ESP32-VirtualMatrixPanel-I2S-DMA.h>
#include <WiFi.h>
#include <time.h>
#include <Adafruit_GFX.h>
#include <WebSocketsClient.h> 

//các font
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/fontclock.h>
#include <Fonts/TomThumb.h>
#include <Fonts/kongtext4pt7b.h>
#include <Fonts/background64x64.h>

// --- Cấu hình NTP ---
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 25200; // GMT+7
const int daylightOffset_sec = 0;

// --- Cấu hình Matrix ---
#define NUM_ROWS 2 // Tổng chiều cao ảo 64x64
#define NUM_COLS 1
#define PANEL_RES_X 64
#define PANEL_RES_Y 32
#define PANEL_CHAIN NUM_ROWS*NUM_COLS
// Cấu hình chân HUB75
#define R1_PIN 25
#define G1_PIN 26
#define B1_PIN 27
#define R2_PIN 14
#define G2_PIN 12
#define B2_PIN 13
#define A_PIN 32
#define B_PIN 33
#define C_PIN 21
#define D_PIN 17
#define E_PIN 15
#define LAT_PIN 4
#define OE_PIN 22
#define CLK_PIN 16
MatrixPanel_I2S_DMA *dma_display = nullptr;
VirtualMatrixPanel 	*virtualDisp = nullptr;
#define VIRTUAL_MATRIX_CHAIN_TYPE CHAIN_BOTTOM_LEFT_UP

const char* ssid = "Sang"; //Tên wifi
const char* password = "123456789"; 

// const char* serverIP  ="192.168.213.159";
const char* serverIP  ="sang.local";
const int serverWSPort = 81; 
const char* ws_path = "/esp32"; 

const size_t JSON_DOC_SIZE = 512; 

WebSocketsClient webSocket;

//  Nút nhấn 
#define btnAA 	34 // tang a
#define btnBB 	18 // tang b
#define btnA 	35 // giam a
#define btnB 	19 // giam b
#define btnNext 23
#define btnMode 5 	// chuyển chế độ

// --- Biến màu ---
uint16_t myBLACK, myBLUE, myRED, myGREEN, myWHITE, myMAGENTA, myYELLOW, myCYAN;

// --- Biến Thời gian ---
char currentTimeStr[9] = "";
unsigned long lastTimeUpdate = 0;
const long timeUpdateInterval = 500;
int gio, phut, giay, ngay, thang, nam, thu;
const char* weekdays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
uint8_t r =0;

// --- Biến Trạng thái Trận đấu (SÂN 1) ---
String teamNames[4] = {"A", "B", "C", "D"}; // Sân 1 là A, B, C, D
String memberNames[4][2] = {
	{"1", "2"}, {"1", "2"}, {"1", "2"}, {"1", "2"}
};
int matchScores[6][2] = {0};

int matchPairs_San1[6][2] = {
	{0, 1}, {2, 3}, {0, 2}, {1, 3}, {0, 3}, {1, 2}
};
	
int scoreA=0;
int modekt = 0; 
int scoreB=0;
bool matchFinished = false;
int currentMatch = 0;
int totalMatches = 6;
int totalScores[4]={0,0,0,0}; // tong diem 4 doi

int teamA_idx = 0;
int teamB_idx = 1;

int servingTeam = 0;
int servingMemberA = 1;
int servingMemberB = 2;

bool mode_cd = 0;
unsigned long previousMillis = 0;
int lastMode_cd = -1;

// --- Biến cho chữ chạy 
// DH SU PHAM KY THUAT TPHCM
// DO AN TOT NGHIEP 
// DH CONG NGHE KY THUAT TPHCM MAY TINH DIEM PICKLEBALL
// Total Width = (43ký tự x 14px) + (33 khe hở x 2px) + (9 space x 16px) = px
const uint16_t CUSTOM_TEXT_WIDTH = 812; 

static int xpos_scroll = 64; 
static unsigned long lastScroll = 0;
const unsigned long scroll_delay = 35; // Tốc độ cuộn (ms)

bool needFulRedraw = true; // biến cho phép vẽ lại toàn màn hình

void drawTinh() {  // Vẽ các phần tĩnh 
    virtualDisp->setFont();    
    // PHẦN HIỂN THỊ MATCH
    virtualDisp->setTextSize(1);
    virtualDisp->setTextColor(virtualDisp->color565(0,255,0));
    virtualDisp->setCursor(3,0);
    virtualDisp->setFont(&kongtext4pt7b);
    virtualDisp->setTextSize(1);
    virtualDisp->print("Match");
    virtualDisp->setTextColor(virtualDisp->color565(255,106,106));
    virtualDisp->print(currentMatch+1);
    virtualDisp->print("/");
    virtualDisp->print(totalMatches);
    
   // Khung đội
    virtualDisp->drawRect(0, 8, 31, 46, virtualDisp->color565(0,255,255));    
    virtualDisp->drawRect(1, 9, 29, 44, virtualDisp->color565(0,255,255));    
    virtualDisp->drawRect(33, 8, 31, 46, virtualDisp->color565(255,255,0));    
    virtualDisp->drawRect(34, 9, 29, 44, virtualDisp->color565(255,255,0));    
	// khung chia team vs thành viên
		 virtualDisp->drawLine(2,24,28,24,virtualDisp->color565(0,255,255));// ben A
		 virtualDisp->drawLine(35,24,61,24,virtualDisp->color565(255,255,0));// ben B

		  virtualDisp->drawLine(2,34,28,34,virtualDisp->color565(0,255,255));// ben A
		 virtualDisp->drawLine(35,34,61,34,virtualDisp->color565(255,255,0));// ben B
	// chia thanh vien	 
		 virtualDisp->drawLine(15,24,15,33,virtualDisp->color565(0,255,255));// ben B
		 virtualDisp->drawLine(48,24,48,33,virtualDisp->color565(255,255,0));// ben B
		 
		
}

void drawDong() {  // Vẽ các phần động (điểm số, nhấp nháy)
    static unsigned long lastBlink = 0;
    static bool blinkState = false;

        // HANG 1 (Tên đội)
    virtualDisp->setFont(&kongtext4pt7b);
    virtualDisp->setTextSize(2);
    virtualDisp->setTextColor(virtualDisp->color565(250,0,0));
    virtualDisp->setCursor(9,21);
    virtualDisp->print(teamNames[teamA_idx]); 
    virtualDisp->setTextColor(virtualDisp->color565(250,32,133));    
    virtualDisp->setCursor(42,21);
    virtualDisp->print(teamNames[teamB_idx]);
    virtualDisp->setFont(); 

    if (millis() - lastBlink > 500) {
        blinkState = !blinkState;
        lastBlink = millis();
    }
    
    // Xóa vùng điểm số trước khi vẽ lại
    virtualDisp->fillRect(2, 36, 26, 15, myBLACK);  // Xóa vùng điểm A 
    virtualDisp->fillRect(38, 36, 24, 15, myBLACK); // Xóa vùng điểm B

    // HANG 3 (Điểm số)
       virtualDisp->setTextColor(virtualDisp->color565(250,0,0));
       virtualDisp->setCursor(6,36);
       virtualDisp->setTextSize(2);
       virtualDisp->print(String(scoreA));

       virtualDisp->setTextColor(virtualDisp->color565(250,32,133));
       virtualDisp->setCursor(38,36);
   	   virtualDisp->setTextSize(2);
       virtualDisp->print(String(scoreB));
    virtualDisp->setTextSize(1);
    
    // Thành viên và Nhấp nháy giao bóng (chỉ cập nhật màu)
    uint16_t colorA1 = virtualDisp->color565(18,164,213);
    uint16_t colorA2 = virtualDisp->color565(18,164,213);
    uint16_t colorB1 = virtualDisp->color565(240,217,67);
    uint16_t colorB2 = virtualDisp->color565(240,217,67);

    if (servingTeam == 0) { 
        if (servingMemberA == 1 && blinkState) colorA1 = virtualDisp->color565(255,128,0);
        if (servingMemberA == 2 && blinkState) colorA2 = virtualDisp->color565(255,128,0);
    } else { 
        if (servingMemberB == 1 && blinkState) colorB1 = virtualDisp->color565(255,128,0);
        if (servingMemberB == 2 && blinkState) colorB2 = virtualDisp->color565(255,128,0);
    }
    virtualDisp->setFont(&kongtext4pt7b);
    // Xóa và vẽ lại vùng thành viên (để cập nhật màu nhấp nháy)
    virtualDisp->fillRect(5, 26, 3, 7, myBLACK);  // Xóa vùng A1
    virtualDisp->setTextColor(colorA1);
    virtualDisp->setCursor(5, 32);
    virtualDisp->print(memberNames[teamA_idx][0]);
    
    virtualDisp->fillRect(21, 26, 5, 8, myBLACK);  // Xóa vùng A2
    virtualDisp->setTextColor(colorA2);
    virtualDisp->setCursor(21, 32);
    virtualDisp->print(memberNames[teamA_idx][1]);
    
    virtualDisp->fillRect(38, 26, 3, 7, myBLACK);  // Xóa vùng B1
    virtualDisp->setTextColor(colorB1);
    virtualDisp->setCursor(38, 32);
    virtualDisp->print(memberNames[teamB_idx][0]);
    
    virtualDisp->fillRect(53, 26, 5, 8, myBLACK);  // Xóa vùng B2
    virtualDisp->setTextColor(colorB2);
    virtualDisp->setCursor(53, 32);
    virtualDisp->print(memberNames[teamB_idx][1]);
		virtualDisp->setFont(); 
}

bool isMatchEnded(){
    bool currentMatchEnded = false;
    if ((scoreA >= 11 && (scoreA - scoreB >= 2)) || (scoreA == 20 )){
        currentMatchEnded = true;
    }
    if ((scoreB >= 11 && (scoreB - scoreA >= 2)) || (scoreB == 20 )) {
        currentMatchEnded = true; 
    }
    if (currentMatchEnded && !matchFinished) {
        if (scoreA > scoreB) totalScores[teamA_idx]++;
        else if (scoreB > scoreA) totalScores[teamB_idx]++;
        matchFinished = true; // Đặt cờ kết thúc
        return true;
    }
    return matchFinished;
}
void showWinner() {
    static unsigned long lastBlink = 0;
    static bool visible = true;
    if (!matchFinished) {
        // Xóa vùng winner nếu trận chưa kết thúc
        virtualDisp->fillRect(0, 54, 64, 10, myBLACK);
        return; 
    }
    if (millis() - lastBlink > 300) {
        visible = !visible;
        lastBlink = millis();
    }
    // Xóa vùng winner trước khi vẽ
    virtualDisp->fillRect(0, 54, 64, 10, myBLACK);
    String winner = "";
    if ((scoreA > scoreB)) winner = teamNames[teamA_idx];
    else if ((scoreB > scoreA)) winner = teamNames[teamB_idx];
    else winner = "DRAW"; 
    if (visible) {
        virtualDisp->setFont(&kongtext4pt7b);
        virtualDisp->setTextSize(1);
        virtualDisp->setTextColor(virtualDisp->color565(255, 255, 0));
        virtualDisp->setCursor(5, 63); 
        virtualDisp->print("WINNER:");
        virtualDisp->setTextColor(virtualDisp->color565(0,255,0));
        virtualDisp->setCursor(53, 63);
        virtualDisp->print(winner);
        virtualDisp->setFont(); 
    }
}


void ShowEnd(){
    virtualDisp->clearScreen();

    virtualDisp->setFont(&kongtext4pt7b);
    virtualDisp->setTextSize(1);  // Chuyển font size xuống 1
    virtualDisp->setTextColor(virtualDisp->color565(255, 255, 0));
    
    // Hiển thị dàn chữ "GIAI DAU" mỗi chữ 1 dòng hoặc cách dòng hợp lý
    virtualDisp->setCursor(0, 10);
    virtualDisp->print("TOTAL");

    // Hiển thị tổng điểm 4 đội bên dưới
    virtualDisp->setCursor(2, 20);
    virtualDisp->printf("%s: %d", teamNames[0].c_str(), totalScores[0]);
    virtualDisp->setCursor(2, 32);
    virtualDisp->printf("%s: %d", teamNames[1].c_str(), totalScores[1]);

    virtualDisp->setCursor(2, 46);
    virtualDisp->printf("%s: %d", teamNames[2].c_str(), totalScores[2]);
    virtualDisp->setCursor(2, 60);
    virtualDisp->printf("%s: %d", teamNames[3].c_str(), totalScores[3]);
}

void nextMatch() {
    scoreA = 0;
    scoreB = 0;
    matchFinished = false;
    
    if (currentMatch < totalMatches) {
        currentMatch++;
        if (currentMatch < totalMatches) { 
            teamA_idx = matchPairs_San1[currentMatch][0];
            teamB_idx = matchPairs_San1[currentMatch][1];
            needFulRedraw = true;  // Buộc vẽ lại toàn bộ cho trận mới
        }
    } else {
        currentMatch = totalMatches; 
    }
    servingTeam = 0;
    servingMemberA = 1;
    servingMemberB = 2; 
}

void updateServing(int teamScored){
		if(teamScored ==0){ 
			if (servingTeam == 0){} 
			else { 
				servingTeam = 0;
				servingMemberA = (servingMemberA == 1) ? 2 : 1;
			}
		}
		else { 
			if (servingTeam == 1){} 
			else { 
				servingTeam = 1;
				servingMemberB = (servingMemberB == 2) ? 1 : 2;
			}
		}
}

void sendData() {
	if (webSocket.isConnected()) {
		DynamicJsonDocument doc(1024);
		
		doc["courtId"] = "court1"; 
		doc["match"] = currentMatch;
		doc["scoreA"] = scoreA;
		doc["scoreB"] = scoreB;
		doc["teamA"] = teamNames[teamA_idx]; 
		doc["teamB"] = teamNames[teamB_idx];
		doc["totalA"] = totalScores[0];
		doc["totalB"] = totalScores[1];
		doc["totalC"] = totalScores[2];
		doc["totalD"] = totalScores[3];

		doc["finished"] = matchFinished ? 1 : 0; 
		doc["endd"] = (currentMatch == totalMatches); 
     
		JsonArray scores = doc.createNestedArray("matchScores");
		for (int i = 0; i < totalMatches; i++) {
			JsonArray matchScore = scores.createNestedArray();
			matchScore.add(matchScores[i][0]);
			matchScore.add(matchScores[i][1]);
		}

		String payload;
		serializeJson(doc, payload);
		webSocket.sendTXT(payload);
		
		Serial.println("Đã gửi JSON (Sân 1):");
		Serial.println(payload);

	} else {
		Serial.println("WebSocket chưa kết nối, không thể gửi data.");
	}
}

void updateTime() {
		struct tm timeinfo;
		if(getLocalTime(&timeinfo)) {
			 thu = timeinfo.tm_wday;
			 gio = timeinfo.tm_hour;
			 phut = timeinfo.tm_min;
			 giay = timeinfo.tm_sec;
			 ngay = timeinfo.tm_mday;
			 thang = timeinfo.tm_mon + 1;
			 nam = timeinfo.tm_year + 1900;
			 sprintf(currentTimeStr, "%02d:%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
		}
}

int lastHour=-1, lastMinute=-1, lastSecond=-1;
void kim(){
	if(gio != lastHour || phut != lastMinute)
    virtualDisp->fillRect(10, 8 , 45, 22, myBLACK);
		virtualDisp->setTextColor(myMAGENTA);
		virtualDisp->setFont(&FreeSansBold9pt7b);
		virtualDisp->setTextSize(1);
		virtualDisp->setCursor(10,20);
		virtualDisp->printf("%02d:%02d", gio, phut);
		lastHour = gio;
    lastMinute = phut;
}

void date(){
		virtualDisp->setFont();
		virtualDisp->setCursor(17, 30);
		virtualDisp->setFont(&FreeSansBold9pt7b);
		virtualDisp->setTextColor(myGREEN);
		virtualDisp->print(weekdays[thu]);

		virtualDisp->setFont(&kongtext4pt7b);
		virtualDisp->setCursor(3, 45);
		virtualDisp->setTextSize(1);
		virtualDisp->setTextColor(myRED);
		virtualDisp->printf("%02d", ngay);
		virtualDisp->setTextColor(myYELLOW);
		virtualDisp->printf("/%02d", thang);
		virtualDisp->setTextColor(myCYAN);
		virtualDisp->printf("/%02d", nam%100); 	
		virtualDisp->setFont();
}

uint16_t colorWheel(uint8_t pos) {
		if(pos < 85) {
			return dma_display->color565(pos * 3, 255 - pos * 3, 0);
		} else if(pos < 170) {
			pos -= 85;
			return dma_display->color565(255 - pos * 3, 0, pos * 3);
		} else {
			pos -= 170;
			return dma_display->color565(0, pos * 3, 255 - pos * 3);
		}
}

void displayClockAndScrollText(String text) {
	const uint16_t text_width = CUSTOM_TEXT_WIDTH; 
	const uint8_t ypos = 62; // Vị trí Y cố định

	if (millis() - lastScroll >= scroll_delay) {
		lastScroll = millis();
	// ---xóa phần chữ chạy ---
   virtualDisp->fillRect(0, ypos-10, 64, 20, myBLACK);
		xpos_scroll--;

		if (xpos_scroll < -text_width) { 
			xpos_scroll = virtualDisp->width(); 
		}
	}
		kim(); 	
    date(); 
	
	virtualDisp->setFont(&kongtext4pt7b);
	virtualDisp->setTextSize(2); 
	virtualDisp->setCursor(xpos_scroll, ypos);
	virtualDisp->setTextColor(colorWheel((millis()/10) % 255)); 
	virtualDisp->print(text);
}

void kt_mode() {
    if (digitalRead(btnMode) == LOW) {
        mode_cd = !mode_cd;
        if (mode_cd == 1) {
            xpos_scroll = virtualDisp->width(); 
        }
        needFulRedraw = true;  //  vẽ lại khi chuyển chế độ
        delay(150); 
    }
}

void nutnhan(){ 	
	
	// Tăng điểm A 	
	if (digitalRead(btnAA)==LOW){ 
		if (!matchFinished && currentMatch < totalMatches) { 
			scoreA++;
			updateServing(0);
			modekt = 0;
			if (isMatchEnded()) { 
				matchScores[currentMatch][0] = scoreA;
				matchScores[currentMatch][1] = scoreB;
			}
			sendData(); 
		}
		delay(150); 
	} 

	// Giảm điểm A
	if (digitalRead(btnA)==LOW){
		if (!matchFinished && currentMatch < totalMatches) {
			if (scoreA > 0) { 
					scoreA--; 
					sendData(); 
			}
		}
		delay(200);
	}
	
	// Tăng điểm B 	
	if (digitalRead(btnBB)==LOW){
		if (!matchFinished && currentMatch < totalMatches) {
			scoreB++;
			modekt = 0;
			updateServing(1);
			if (isMatchEnded()) {
				matchScores[currentMatch][0] = scoreA;
				matchScores[currentMatch][1] = scoreB;
			}
			sendData();
		}
		delay(200);
	}
	
	// Giảm điểm B
	if (digitalRead(btnB)==LOW){
		if (!matchFinished && currentMatch < totalMatches) { 
			if (scoreB > 0) { 	
					scoreB--; 
					sendData(); 
			}
		}
		delay(200);
	}
	
	// Nút NEXT
	if (digitalRead(btnNext)==LOW){
		if (currentMatch >= totalMatches){ 
			// Reset toàn bộ giải đấu
			currentMatch = 0;
			teamA_idx = matchPairs_San1[currentMatch][0];
			teamB_idx = matchPairs_San1[currentMatch][1];
			matchFinished = false;
			scoreA = 0; 
			scoreB = 0;
			modekt = 0;
			
			for (int k=0; k<4; k++){
				totalScores[k] = 0;
			}
			for (int i = 0; i < 6; i++) {
				matchScores[i][0] = 0;
				matchScores[i][1] = 0;
			}
			sendData(); // Gửi dữ liệu reset
			needFulRedraw = true; 
		}
		else { 
			if (!matchFinished) return; 
			
			// modekt = 1; // Đánh dấu là vừa kết thúc 1 trận
			// sendData(); // Gửi dữ liệu lần cuối 
			
			nextMatch(); 
			
			// modekt = 0; // Reset
			if(currentMatch < totalMatches) {
				sendData(); // Gửi dữ liệu của trận mới (score 0-0)
			}
            needFulRedraw = true; 
		}
		delay(200); 	 	
	} 	 	
}

void webSocketEvent(WStype_t type, uint8_t *payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      Serial.println("Đã kết nối WebSocket!");
      sendData(); 
      break;
    case WStype_DISCONNECTED:
      Serial.println("Mất kết nối WebSocket!");
      break;
    case WStype_TEXT:
      Serial.print("[WS] Nhận lệnh JSON: ");
      Serial.println((char*)payload);
      StaticJsonDocument<JSON_DOC_SIZE> doc;
      DeserializationError error = deserializeJson(doc, payload, length);

      if (error) {
          Serial.print(F("Lỗi phân tích JSON: "));
          Serial.println(error.f_str());
          return;
      }

      const char* command = doc["command"] | "UNKNOWN";
      // tăng điểm đội A
      if (strcmp(command, "BTN_AA") == 0) {
            if (!matchFinished && currentMatch < totalMatches) { 
                scoreA++;
                updateServing(0);
                if (isMatchEnded()) { 
                    matchScores[currentMatch][0] = scoreA;
                    matchScores[currentMatch][1] = scoreB;
                }
                sendData(); // Gửi lại trạng thái mới
            }
        }
      else if (strcmp(command, "BTN_BB") == 0) {
            if (!matchFinished && currentMatch < totalMatches) { 
                scoreB++;
                updateServing(1);
                if (isMatchEnded()) { 
                    matchScores[currentMatch][0] = scoreA;
                    matchScores[currentMatch][1] = scoreB;
                }
                sendData(); // Gửi lại trạng thái mới
            }
        }
      // giảm điểm A  
      else if (strcmp(command, "BTN_A") == 0) {
            if (!matchFinished && currentMatch < totalMatches && scoreA > 0) {
                scoreA--;
                sendData();
            }
        }
      else if (strcmp(command, "BTN_B") == 0) {
            if (!matchFinished && currentMatch < totalMatches && scoreB > 0) {
                scoreB--;
                sendData();
            }
        }  
      else if (strcmp(command, "BTN_NEXT") == 0) {
             if (currentMatch >= totalMatches){ 
                // Reset toàn bộ giải đấu (nếu đã kết thúc)
                currentMatch = 0;
                teamA_idx = matchPairs_San1[currentMatch][0];
                teamB_idx = matchPairs_San1[currentMatch][1];
                matchFinished = false;
                scoreA = 0; 
                scoreB = 0;
                modekt = 0;
                for (int k=0; k<4; k++) totalScores[k] = 0;
                for (int i = 0; i < 6; i++) {
                    matchScores[i][0] = 0;
                    matchScores[i][1] = 0;
                }
                sendData(); // Gửi dữ liệu reset
                needFulRedraw = true; 
            } else { 
                if (!matchFinished) return; // Nếu chưa kết thúc, không làm gì cả
          
                nextMatch(); // Chuyển sang trận mới
                
                // modekt = 0;
                if(currentMatch < totalMatches) {
                    sendData(); // Gửi dữ liệu của trận mới (score 0-0)
                }
                needFulRedraw = true;
            }
        }
      else if (strcmp(command, "BTN_MODE") == 0){
        mode_cd = !mode_cd;
            if (mode_cd == 1) {
            }
            needFulRedraw = true;
      }      
      if (strcmp(command, "SET_SCORE") == 0) {
          // Nhận lệnh SET_SCORE 
          int newScoreA = doc["scoreA"] | scoreA; 
          int newScoreB = doc["scoreB"] | scoreB;
          int newServingTeam = doc["servingTeam"] | servingTeam; 
          
          if (currentMatch < totalMatches) {
              scoreA = newScoreA; 
              scoreB = newScoreB;
              servingTeam = newServingTeam; // Cập nhật người giao bóng
              
              Serial.printf(">> LỆNH ĐIỂM TỪ WS: A:%d - B:%d, Giao: %d\n", scoreA, scoreB, servingTeam);
              
              // Kiểm tra xem trận đấu có kết thúc không sau khi Admin set điểm
              if (isMatchEnded()) { 
                  matchScores[currentMatch][0] = scoreA;
                  matchScores[currentMatch][1] = scoreB;
              }
              sendData(); 
          }
      } 
          
      else if (strcmp(command, "RESET_ALL") == 0) { // Đặt lệnh là RESET_ALL
          // Nhận lệnh RESET_ALL 

          currentMatch = 0;
          teamA_idx = matchPairs_San1[currentMatch][0];
          teamB_idx = matchPairs_San1[currentMatch][1];
          matchFinished = false;
          scoreA = 0; 
          scoreB = 0;
          modekt = 0;
          for (int k=0; k<4; k++) totalScores[k] = 0;
          for (int i = 0; i < 6; i++) {
              matchScores[i][0] = 0;
              matchScores[i][1] = 0;
          }
          Serial.println(">> LỆNH RESET TOÀN BỘ TỪ WS");
          needFulRedraw = true;
          sendData(); 
      }
      break;
  }
}

void setup() {
    	Serial.begin(115200);
	Serial.println("Starting setup Sân 1...");
	
	// Config Matrix
	HUB75_I2S_CFG mxconfig(PANEL_RES_X, PANEL_RES_Y, PANEL_CHAIN);
	mxconfig.gpio.r1 = R1_PIN; mxconfig.gpio.g1 = G1_PIN; mxconfig.gpio.b1 = B1_PIN; mxconfig.gpio.r2 = R2_PIN;	mxconfig.gpio.g2 = G2_PIN;	mxconfig.gpio.b2 = B2_PIN;	mxconfig.gpio.a = A_PIN;	mxconfig.gpio.b = B_PIN;	mxconfig.gpio.c = C_PIN;	mxconfig.gpio.d = D_PIN;	mxconfig.gpio.e = E_PIN; 		mxconfig.gpio.lat = LAT_PIN;	mxconfig.gpio.oe = OE_PIN; mxconfig.gpio.clk = CLK_PIN;	mxconfig.driver = HUB75_I2S_CFG::FM6126A;
	mxconfig.i2sspeed = HUB75_I2S_CFG::HZ_15M;

	dma_display = new MatrixPanel_I2S_DMA(mxconfig);
	dma_display->begin();
	dma_display->setBrightness8(90);
	dma_display->clearScreen();
	delay(10);
	// Khởi tạo VirtualMatrix 64x64
	virtualDisp = new VirtualMatrixPanel((*dma_display), NUM_ROWS, NUM_COLS, PANEL_RES_X, PANEL_RES_Y, VIRTUAL_MATRIX_CHAIN_TYPE);

	// Config nút nhấn
	pinMode(btnAA, INPUT);
	pinMode(btnBB, INPUT);
	pinMode(btnNext, INPUT);
	pinMode(btnB, INPUT);
	pinMode(btnA, INPUT);
	pinMode(btnMode, INPUT);

	// Kết nối WiFi
	WiFi.mode(WIFI_STA);
	WiFi.begin(ssid, password);
	Serial.print("Connecting to WiFi");
	int attempts = 0;
	while (WiFi.status() != WL_CONNECTED && attempts < 20) {
			delay(500);
			Serial.print(".");
			attempts++;
	}
	
	if (WiFi.status() == WL_CONNECTED) {
			Serial.println("\nConnected! ESP32 IP: " + WiFi.localIP().toString());
			
			// Cấu hình thời gian
			configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
			updateTime(); 

			// Khởi tạo màu
			myBLACK = virtualDisp->color565(0,0,0);
			myBLUE = virtualDisp->color565(0,0,255);
			myRED = virtualDisp->color565(255,0,0);
			myGREEN = virtualDisp->color565(0,255,0);
			myWHITE = virtualDisp->color565(255,255,255);
			myMAGENTA = virtualDisp->color444(15,0,15);
			myYELLOW = virtualDisp->color444(15,15,0);
			myCYAN = virtualDisp->color444(0,15,15);

			// Khởi tạo WebSocket 
			webSocket.begin(serverIP, serverWSPort, ws_path);
			webSocket.onEvent(webSocketEvent);
			webSocket.setReconnectInterval(5000); 
	} else {
			Serial.println("\nWiFi connection failed!");
	}

	// Khởi tạo trận đấu đầu tiên
	teamA_idx = matchPairs_San1[currentMatch][0];
	teamB_idx = matchPairs_San1[currentMatch][1];

	virtualDisp-> clearScreen();
	virtualDisp->fillScreen(myGREEN); delay(1000);
	virtualDisp->clearScreen();
    needFulRedraw = true;
}

void loop() {
    unsigned long currentMillis = millis();
    
    webSocket.loop(); 

    // Cập nhật thời gian
    if (currentMillis - lastTimeUpdate >= timeUpdateInterval) {
        lastTimeUpdate = currentMillis;
        updateTime();
    }
    
    kt_mode(); 

    if (mode_cd == 0) {
        // Chế độ điểm số: Cập nhật sau mỗi 500ms
        static unsigned long lastUpdate = 0;
        if (currentMillis - lastUpdate >= 500) {
            lastUpdate = currentMillis;
            
            if (needFulRedraw) {
                virtualDisp->clearScreen(); 
                if (currentMatch < totalMatches) {
                    drawTinh();
                } else {
                    ShowEnd();
                }
                needFulRedraw = false;
            }
            
            if (currentMatch < totalMatches) {
                drawDong();
                showWinner();
            } else {
							  
                ShowEnd();  
            }
        }
        nutnhan(); 
    }
   if (mode_cd == 1) {
      if (needFulRedraw) {
        virtualDisp->clearScreen();
        needFulRedraw = false;
      }
			
    static unsigned long lastScrollDraw = 0;
		if (currentMillis - lastScrollDraw >= scroll_delay) { 
			lastScrollDraw = currentMillis;

			displayClockAndScrollText(String("DH CONG NGHE KY THUAT TPHCM MAY TINH DIEM PICKLEBALL"));
		}
   }
}


