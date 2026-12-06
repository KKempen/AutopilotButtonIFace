#include <Arduino.h>
#include <ArduinoOTA.h>
#include <WiFiManager.h>
#include <WiFiClient.h>
#include <WiFiUdp.h>

#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>

#include "morse.h"
#include "pyPilotMessages.h"
#include "pyPilotIface.h"

#define UPDATE_INTERVAL     200
#define RETRY_INTERVAL      3000
#define KEEP_ALIVE_INTERVAL 3000

#define BEEP(dly)             \
  digitalWrite(BUZZER, HIGH); \
  delay(dly);                 \
  digitalWrite(BUZZER, LOW);

#define AP_LED_ON       LOW
#define AP_LED_OFF      HIGH  
#define AP_LED          D7

#define COM_DEC_STBY    D8
#define COM_INC_AUTO    D6

#define DEC_INC_1       D2
#define DEC_INC_10      D3
#define AUTO_STBY       D4

#define HOSTNAME "AutohelmIface"
#define HOST "Openplotter.local"
// #define HOST "192.168.5.1"
#define PORT 23322

unsigned char inBuf[1024];
WiFiClient client;

enum tillerPilotStatus AP_state;

enum commands scanKeys(void);
void printWiFiStatus(void); 
void configArduinoOTA(void);

WiFiEventHandler gotConnectedEventHandler, gotIpEventHandler, disconnectedEventHandler;
bool connectionReset; 
bool connectionLost;
unsigned long retryAt;

void setup() {
  Serial.begin(115200);

  pinMode(AP_LED, OUTPUT);
  digitalWrite(AP_LED, AP_LED_OFF);
  
  pinMode(BUZZER, OUTPUT);

  // Config keypadpins
  digitalWrite(COM_DEC_STBY, HIGH);
  digitalWrite(COM_INC_AUTO, HIGH);
  pinMode(COM_DEC_STBY, OUTPUT);
  pinMode(COM_INC_AUTO, OUTPUT);
  pinMode(DEC_INC_1, INPUT_PULLUP);
  pinMode(DEC_INC_10, INPUT_PULLUP);
  pinMode(AUTO_STBY, INPUT_PULLUP);

  // WiFiManager wm;
  // wm.resetSettings();
  // wm.autoConnect(HOSTNAME);

  Serial.println();  
  WiFi.mode(WIFI_STA);
  // WiFi.begin("Kempeneers-Maris", "Handwoordenboek");
  WiFi.begin("Openplotter", "Handwoordenboek");
  
  while(WiFi.status() != WL_CONNECTED) 
  {
    delay(1000);
    Serial.print(".");
  }

  if (WiFi.isConnected()) printWiFiStatus();
  else 
  {
    // Reset
    delay(5000);
    ESP.reset();
  }
  
  gotConnectedEventHandler = WiFi.onStationModeConnected([](const WiFiEventStationModeConnected& event)
  {
    Serial.print(HOSTNAME);
    Serial.println(" connected to WiFiAP.");
  });

  gotIpEventHandler = WiFi.onStationModeGotIP([](const WiFiEventStationModeGotIP& event) 
  {
    printWiFiStatus();
    connectionLost = false;
  });

  disconnectedEventHandler = WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected& event) 
  {
    if (!connectionLost) {
      connectionLost = true;
      Serial.print(HOSTNAME);
      Serial.println(" disconnected from WiFi.");
      Serial.print("Connection to \"");
      Serial.print(HOST);
      Serial.println("\" lost.");
      client.stop();
    }
  });

  bool succes = client.connect(HOST, PORT); 
  if (succes) {
    Serial.println("Connected to Pypilot");
    client.setNoDelay(true); // Cruciaal: stuur commando's direct zonder TCP-vertraging
    client.setTimeout(200);
    client.print("watch={\"ap.heading\":0}\n");
    client.print("watch={\"ap.heading_command\":0}\n");
    client.print("watch={\"ap.heading_error\":0}\n");
    client.print("watch={\"ap.enabled\":0}\n");
  } else {
    // Try again in the loop
    retryAt = millis() + RETRY_INTERVAL;
  }

  configArduinoOTA();
  Serial.println("Setup done, entering loop ...");
}

void loop() {
  static unsigned long nextCycle, nextHeartbeat;
  static int cntDown;
  static bool commandPending;
  static bool autoReqPending;

  static headers pyPilotHeaders;
  static status  pyPilotStatus;

  unsigned long now;
  float tmp;
  int inBufCnt;

  now = millis();

  // Process OTA requests
  ArduinoOTA.handle();

  // Reconnect if connection has been reset 
  if (!client.connected() && now > retryAt) {
    Serial.print("Connection reset, reconnecting to \"");
    Serial.print(HOST);
    Serial.println("\" ...");

    bool succes = client.connect(HOST, PORT); 
    if (succes) {
      client.setNoDelay(true); // Cruciaal: stuur commando's direct zonder TCP-vertraging
      client.setTimeout(200);
      client.print("watch={\"ap.heading\":0}\n");
      client.print("watch={\"ap.heading_command\":0}\n");
      client.print("watch={\"ap.heading_error\":0}\n");
      client.print("watch={\"ap.enabled\":0}\n");
      delay(100);
    } else {
      // Lets try again soon
      connectionReset = true;
      retryAt = now + RETRY_INTERVAL;
      return;
    }
  }

  // No point in continuing the loop if the WiFi connection is lost
  if (connectionLost) {
    digitalWrite(AP_LED, AP_LED_OFF);
    return;
  }

  // Read incomming messages
  while (client.available()) 
  {
    inBufCnt = client.readBytesUntil('\n', inBuf, sizeof(inBuf)-1);
    inBuf[inBufCnt] = '\0';

    // Process received messages 
    if(parseMessage((char*) inBuf)) 
    {
      // Splitst header and data
      if (strcmp(message.header, pyPilotHeaders.heading) == 0) 
      {
        // Update current "heading"
        sscanf(message.value, "%f", &pyPilotStatus.heading);
      } 
      else if (strcmp(message.header, pyPilotHeaders.heading_command) == 0) 
      {
        // Update "heading command"
        sscanf(message.value, "%f", &pyPilotStatus.heading_command);
      } 
      else if (strcmp(message.header, pyPilotHeaders.heading_error) == 0) 
      {

        // Update "heading_error"
        sscanf(message.value, "%f", &pyPilotStatus.heading_error);
      } 
      else if (strcmp(message.header, pyPilotHeaders.enabled) == 0) 
      {
        // Update "enabled"
        pyPilotStatus.enabled = (strcmp(message.value, "true") == 0) ? true : false;
      }
    }
  }    

  if (now >= nextHeartbeat) 
  {
    nextHeartbeat = now + KEEP_ALIVE_INTERVAL;
    if (client.connected()) 
      client.print("watch={\"ap.enabled\":1}\n");
  }

  if (now >= nextCycle) 
  {
    nextCycle = now + UPDATE_INTERVAL;
    // Serial.print("Pypilot engaged: ");
    // Serial.println(pyPilotStatus.enabled ? "True" : "False");
    
    // Read the keypad
    enum commands command = scanKeys();
    Serial.printf("Command: %i\r", command);

    if (!pyPilotStatus.enabled) {
      // Autopilot disengaged
      if (AP_state == AUTO) {
        AP_state = STBY;
        flashMessage("stby");
      }

      digitalWrite(AP_LED, !digitalRead(AP_LED));
   
      if (commandPending) {
        if (--cntDown <= 0) {
          client.print("servo.command=0\n");
          commandPending = false;
        } else {
          Serial.printf("cntDown = %i\n", cntDown);
        }
      }

      switch(command) {
        case Auto:
          client.printf("ap.heading_command=%f\n", pyPilotStatus.heading);
          client.print("ap.enabled=true\n");
          autoReqPending = true;
          // BEEP(50);
          break;

        case Dec10:         // Do not reverse order!
          cntDown += 5;     // Servo on-time depends on cntDown * UPDATE_INTERVAL
        case Dec1:
          cntDown += 1;
          BEEP(50);
          commandPending = true;
          client.print("servo.command=1\n");
          break;
        
        case Inc10:         // Do not reverse order!
          cntDown += 5;     // Servo on-time depends on cntDown * UPDATE_INTERVAL
        case Inc1:
          cntDown += 1;
          BEEP(50);
          commandPending = true;
          client.print("servo.command=-1\n");
          break;
        default:
          break;
      }

    } else {
      // Autopilot engaged
      digitalWrite(AP_LED, AP_LED_ON);
      // If the AP_LED isn't lit the AP has just been set, acknowledge using morse
      if (autoReqPending || AP_state == STBY) {
        flashMessage("auto");
        autoReqPending = false;
        AP_state = AUTO;
      }
      
      if (commandPending) {
        client.print("servo.command=0\n");
        commandPending = false;
      }

      if(abs(pyPilotStatus.heading_error) > 10) {
        Serial.print("Status: ");
        Serial.print(pyPilotStatus.heading_error);
        Serial.print(" degrees off course, heading command = ");
        Serial.println(pyPilotStatus.heading_command);
        BEEP(20);
      }

      switch(command) {
        case Standby:
          client.print("ap.enabled=false\n");
          break;
        
        case TackPort:
          tmp = pyPilotStatus.heading_command - 100;
          tmp = (tmp <= 0) ? tmp + 360 : tmp;  
          client.printf("ap.heading_command=%f\n", tmp);
          flashMessage("re");
          break;
  
        case TackStarboard:
          tmp = pyPilotStatus.heading_command + 100;
          tmp = (tmp >= 360) ? tmp - 360 : tmp;  
          client.printf("ap.heading_command=%f\n", tmp);
          flashMessage("re");
          break;
        
        case Dec1:
        case Dec10:         
          tmp = pyPilotStatus.heading_command - ((command == Dec10) ? 10 : 1);
          tmp = (tmp <= 0) ? tmp + 360 : tmp;  
          client.printf("ap.heading_command=%f\n", tmp);
          BEEP(50);
          break;

        case Inc1: 
        case Inc10:
          tmp = pyPilotStatus.heading_command + ((command == Inc10) ? 10 : 1);
          tmp = (tmp >= 360) ? tmp - 360 : tmp;  
          client.printf("ap.heading_command=%f\n", tmp);
          BEEP(50);
          break;  
        
        default:
          break;
      }
    } 
  }  
}

enum commands scanKeys(void) {
  enum commands command = None;

  digitalWrite(COM_DEC_STBY, LOW); 
  delay(5);
  
  if(digitalRead(DEC_INC_1) == 0 && digitalRead(DEC_INC_10) == 0) command = TackPort;
  else if(digitalRead(DEC_INC_1) == 0)  command = Dec1;
  else if(digitalRead(DEC_INC_10) == 0) command = Dec10;
  else if(digitalRead(AUTO_STBY) == 0)  command = Standby;

  digitalWrite(COM_DEC_STBY, HIGH);
  digitalWrite(COM_INC_AUTO, LOW);
  delay(5);

  if(digitalRead(DEC_INC_1) == 0 && digitalRead(DEC_INC_10) == 0) command = TackStarboard;
  else if(digitalRead(DEC_INC_1) == 0)  command = Inc1;
  else if(digitalRead(DEC_INC_10) == 0) command = Inc10;
  else if(digitalRead(AUTO_STBY) == 0)  command = Auto;

  digitalWrite(COM_INC_AUTO, HIGH);
  return command;
}

void printWiFiStatus(void) {
  Serial.println();
  Serial.print("SSID: ");
  Serial.println(WiFi.SSID());
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  Serial.print("Signal strength (RSSI): ");
  Serial.print(WiFi.RSSI());
  Serial.println(" dBm");
}

void configArduinoOTA(void) {
  // ArduinoOTA.setPort(8266);
  // Hostname defaults to esp8266-[ChipID]
  // No authentication by default
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword((const char *)"Handwoordenboek");

  ArduinoOTA.onStart([]() {
    Serial.println("Start");
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("ESP-OTA: Progress: %u%%\r", (progress / (total / 100)));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("ESP-OTA: Auth Failed");
    else if (error == OTA_BEGIN_ERROR) Serial.println("ESP-OTA: Begin Failed");
    else if (error == OTA_CONNECT_ERROR) Serial.println("ESP-OTA: Connect Failed");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("ESP-OTA: Receive Failed");
    else if (error == OTA_END_ERROR) Serial.println("ESP-OTA: End Failed");
  });

  ArduinoOTA.begin();
}