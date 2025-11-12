#include <Ezo_i2c.h>
#include <Wire.h>
#include <Ezo_i2c_util.h>
#include <SoftwareSerial.h>
#include "rtd_surveyor.h"

Surveyor_RTD RTD = Surveyor_RTD(A0);
SoftwareSerial lora(2, 3);

Ezo_board EC = Ezo_board(100, "EC");
Ezo_board DOM = Ezo_board(99, "DOM");

String inc;
bool cont;

bool sendWithAck(String payload, int maxRetries = 5) {
  int attempts = 0;
  while (attempts < maxRetries) {
    String cmd = "AT+SEND=1," + String(payload.length()) + "," + payload;
    lora.println(cmd);
    Serial.println(cmd);
    
    unsigned long startTime = millis();
    while (millis() - startTime < 5000) {  // Wait up to 5 seconds for ACK
      if (lora.available()) {
        String resp = lora.readStringUntil('\n');
        if (resp.indexOf("+ACK") != -1) {
          Serial.println("ack recieved");
          return true;  // ACK received
        }
      }
    }
    attempts++;
    Serial.println("❌ No ACK. Retrying (" + String(attempts) + "/5)");
    delay(2000); // Optional delay between retries
  }
  return false;
}

void setup() {
  Serial.begin(9600);
  lora.begin(9600);
  Wire.begin();

  cont = true;
}

void loop() {
  float currtemp = RTD.read_RTD_temp_C();
  Serial.println("TEMP: " + String(currtemp));

  if (cont == true) {
    EC.send_read_with_temp_comp(currtemp);
    DOM.send_read_with_temp_comp(currtemp);
    delay(815);
    receive_and_print_reading(EC);
    receive_and_print_reading(DOM);
    Serial.println();

    String currval = String(EC.get_last_received_reading(), 2);
    String currvald = String(DOM.get_last_received_reading(), 2);

    String currvalTotal = "DO:" + currvald + "EC:" + currval + "TEMP:" + currtemp;

    bool success = sendWithAck(currvalTotal);
    if (!success) {
      Serial.println("🚫 Data not acknowledged after 5 attempts.");
    }

    lora.println("AT+MODE=1");

    delay(3600000); // Wait 1 hour

    lora.println("AT+MODE=0");

    delay(500);
  }

  if (lora.available()) {
    inc = lora.readString();
    Serial.println(inc);

    char dataArray[30];
    inc.toCharArray(dataArray, 30);
    char* data = strtok(dataArray, ",");
    data = strtok(NULL, ",");
    data = strtok(NULL, ",");
    Serial.println(data);

    if (strncmp(data, "RF=", 3) == 0) {
      String rfValue = data + 3;
      String rfSend = "AT+CRFOP=" + rfValue;
      lora.println(rfSend);
      delay(10000);
      lora.println("AT+SEND=1," + String(rfSend.length()) + "," + rfSend);
      Serial.println("AT+SEND=1," + String(rfSend.length()) + "," + rfSend);
    }

    if (strncmp(data, "SF=", 3) == 0) {
      String sfValue = data + 3;

      int bw = 7;
      if (sfValue.toInt() == 10) bw = 8;
      if (sfValue.toInt() == 11) bw = 9;

      String sfSend = "AT+PARAMETER=" + sfValue + "," + String(bw) + ",1,12";
      lora.println(sfSend);
      delay(10000);
      lora.println("AT+SEND=1," + String(sfSend.length()) + "," + sfSend);
      Serial.println("AT+SEND=1," + String(sfSend.length()) + "," + sfSend);
    }

    if (strcmp(data, "STOP") == 0) {
      cont = false;
      lora.println("AT+SEND=1,8,SYS=STOP");
      delay(100);
    }

    if (strcmp(data, "PING") == 0) {
      lora.println("AT+SEND=1,4,PING");
      delay(100);
    }

    if (strcmp(data, "CONT") == 0) {
      cont = true;
      lora.println("AT+SEND=1,8,SYS=CONT");
      delay(100);
    }
  }
}
