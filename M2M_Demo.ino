#include "M2M_Communication.h"
#include <Wifi.h>
//This file is a demo main for the M2M connection specifically


//Wifi Info
const char* ssid = "M2M";
const char* password = "123456789";

//enable for whether we are testing as if wifi is already established before the M2M is opened
bool Wifi_test_enable = true;

char wifiName[32];

int myId    = -1;
int otherId = -1;

long randNumber;

uint32_t lastOnlineCheck=0;

//my motor declerations
int motor_1;
int motor_2;
int motor_3;
int motor_4;
int motor_5;



void setup (){
    Serial.begin(115200);
    delay(500);
    //generates random seed for Wifi Name
    randomSeed(micros());
    long randNumber = random(1000);
    
    if (Wifi_test_enable){
        snprintf(wifiName, sizeof(wifiName), "%s-%03ld", ssid, randNumber);
        WifiName=ssid+char(randNumber);
        WiFi.mode(WIFI_AP);
        WiFi.softAP(WifiName, password, 1);
        Serial.println("");
        Serial.print("Wifi Name is");
        Serial.print(WifiName);
        Serial.print("WiFi network up. AP IP address: ");
        Serial.println(WiFi.softAPIP());
    }
    
    myID=nowSetup();
    //soft locks if this device isnt in the MAC registry
    if (myId < 0) {
        Serial.println("M2M setup failed. Check the MAC registry. Halting.");
        while (true) delay(1000);
    }
    otherId = nowGetOtherID(myId);

    Serial.print("device: ");
    Serial.println(myId);
    Serial.print("sending to device: ");
    Serial.println(otherId);

    //generates fake motor signals
    motor_1=random(100);
    motor_2=random(100);
    motor_3=random(100);
    motor_4=random(100);
    motor_5=random(100);


}

void loop (){

    // increases the motor value by the motor number every tick from their random starting point
    motor_1 = (motor_1 + 1) % 101;
    motor_2 = (motor_2 + 2) % 101;
    motor_3 = (motor_3 + 3) % 101;
    motor_4 = (motor_4 + 4) % 101;
    motor_5 = (motor_5 + 5) % 101;

    int sendIds[1] = { otherId };
    //in the order of W, A, S, D, Augar, Spreader
    nowUpdate(myID, motor_1, motor_2, motor_3, motor_4, motor_5, sendIds,1);

    if (millis()-lastOnlineCheck>= 5000){
        checkOnlineStatus();
        lastOnlineCheck=millis();

    }
    if (deviceOnline[otherId]) {
        Serial.print("Other Device id: ");
        Serial.println(deviceState[OtherId].sender_ID);
        Serial.print("Motor 1: ");
        Serial.println(deviceState[OtherId].motor_1);
        Serial.print("Motor 2: ");
        Serial.println(deviceState[OtherId].motor_2);
        Serial.print("Motor 3: ");
        Serial.println(deviceState[OtherId].motor_3);
        Serial.print("Motor 4: ");
        Serial.println(deviceState[OtherId].motor_4);
        Serial.print("Motor 5: ");
        Serial.println(deviceState[OtherId].motor_5);
        Serial.print("Time Recieved: ");
        Serial.println(deviceState[OtherId].timestamp);
    } else {
        Serial.println("Other device offline / no data yet");
    }

    //waits for one second
    delay(1000);
}