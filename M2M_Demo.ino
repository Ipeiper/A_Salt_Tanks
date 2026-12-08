# include <M2M_Commmunication.h>
# include <Wifi.h>
//This file is a demo main for the M2M connection specifically


//Wifi Info
const char* ssid = "M2M";
const char* password = "123456789";

//enable for whether we are testing as if wifi is already established before the M2M is opened
bool Wifi_test_enable = True;

long randNumber;

uint32_t lastOnlineCheck=0;

int OtherId; 

void setup (){
    Serial.begin(115200);
    //generates random seed for Wifi Name
    randomSeed(analogRead(A0));
    randNumber = random(1000)
    
    if (Wifi_test_enable){
        WifiName=ssid+string(randNumber);
        WiFi.mode(WIFI_AP);
        WiFi.softAP(WifiName, password);
        Serial.println("");
        Serial.print("Wifi Name is");
        Serial.print(WifiName);
        Serial.print("WiFi network up. AP IP address: ");
        Serial.println(WiFi.softAPIP());
    }
    
    M2M_Communication.nowSetup();


    //generates fake motor signals
    motor_1=randNumber(100);
    motor_2=randNumber(100);
    motor_3=randNumber(100);
    motor_4=randNumber(100);
    motor_5=randNumber(100);


}

void loop (){

    // increases the motor value by the motor number every tick from their random starting point
    motor_1= motor_1>=100 ? motor_1 + 1 : 0;
    motor_2= motor_2>=100 ? motor_2 + 2 : 0;
    motor_3= motor_3>=100 ? motor_3 + 3 : 0;
    motor_4= motor_4>=100 ? motor_4 + 4 : 0;
    motor_5= motor_5>=100 ? motor_5 + 5 : 0;


    //in the order of W, A, S, D, Augar, Spreader
    M2M_Communication.nowUpdate(M2M_Communication.myID, motor_1, motor_2, motor_3, motor_4, motor_5,millis());

    if (millis()-lastOnlineCheck>= 5000){
        M2M_Communication.checkOnlineStatus();
        lastOnlineCheck=millis();
        for (i,i<=20,i++){
            OtherId = i;
            M2M_Communication.deviceOnline[i] ? break() : ;
        }

    }

    Serial.print("Other Device id: ");
    Serial.println(M2M_Communication[OtherId][0]);
    Serial.print("Motor 1: ");
    Serial.println(M2M_Communication[OtherId][1]);
    Serial.print("Motor 2: ");
    Serial.println(M2M_Communication[OtherId][2]);
    Serial.print("Motor 3: ");
    Serial.println(M2M_Communication[OtherId][3]);
    Serial.print("Motor 4: ");
    Serial.println(M2M_Communication[OtherId][4]);
    Serial.print("Motor 5: ");
    Serial.println(M2M_Communication[OtherId][5]);
    Serial.print("Time Recieved: ");
    Serial.println(M2M_Communication[OtherId][6]);

    //waits for one second
    wait(1000);
}