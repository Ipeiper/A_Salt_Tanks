#include "M2M_Communication.h"
#include <WiFi.h>

//This is where the actions of the funcitons happpens.
//This file should be exclusively fuctions, no startup or loop
//All funcitons here should be called by their name in the .h file of the same name

//Make sure to add this to the main file
/*
#include <WiFi.h>
#include <esp_wifi.h>
*/

//defines type of struct for messages
/*  typedef struct struct_message{
    uint8_t sender_ID;
    int motor_1;
    int motor_2;
    int motor_3;
    int motor_4;
    int motor_5;
    uint32_t timestamp;
  } struct_message;
  struct_message myData;
  */

// defines the devices and their IDs
static uint8_t devices[][6] = {
    {0x58,0x2A,0xBD,0x7D,0xDB,0x9C},
    {0x58,0x2A,0xBD,0x74,0x52,0x08}
};
static int numDevices= sizeof(devices)/sizeof(devices[0]);

//array storing the most recent message from each possible device
struct_message deviceState[M2M_MAX_DEVICES];
//bool describing whether a given device is online
bool deviceOnline[M2M_MAX_DEVICES] = {};
//when that device was last updated
unsigned long lastUpdate[M2M_MAX_DEVICES]   = {};
//the distance to each device
//int deviceDistance[M2M_MAX_DEVICES];
//The Signal Strenth of the last message from each device, default value of -127
int deviceRSSI[M2M_MAX_DEVICES] = {};

static int selfID = -1;
static struct_message myData;

//checks if the signatures have changed
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
static void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len)
#else
static void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
#endif
{
  if (len != (int)sizeof(struct_message)) return;   // reject wrong-size packets

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  if (info == nullptr) return;
  int actualID = MACtoID(info->src_addr, devices, numDevices);
#else
  if (mac == nullptr) return;
  int actualID = MACtoID(mac, devices, numDevices);
#endif

  if (actualID < 0) return;                         // unregistered sender

  struct_message msg;
  memcpy(&msg, incomingData, sizeof(msg));

  if (msg.sender_ID != actualID) return;            // ID doesn't match MAC

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  if (info->rx_ctrl) {
    deviceRSSI[actualID] = info->rx_ctrl->rssi;
  }
#endif

  deviceState[actualID]  = msg;
  deviceOnline[actualID] = true;
  lastUpdate[actualID]   = millis();
}


//runs the setup code for esp now and establishes variables like setup uaually does
//should hold that a list that will be hardcoded for the MAC address and the device names of each. Maybe make it pull from a file called something like DeviceMacRegistry that is a CSV with the macs and device ids
//needs to find the devices MAC address, establish which device that means it is, and start communicating to the others
//returns the devices ID
int nowSetup(){
  //Variables that define devices and device ids. device ID is automatically assigned as the index in the array of the MAC
  //enables WIFI
  wifi_mode_t mode;
  esp_wifi_get_mode(&mode);
  if (mode == WIFI_MODE_NULL) {
    WiFi.mode(WIFI_STA);
  }
  else if (mode == WIFI_MODE_AP) {
    WiFi.mode(WIFI_AP_STA);
  }
  
  // finds mac address
  uint8_t myMAC[6];
  if (!readMacAddress(myMAC))
  {
    Serial.println("Failed to read MAC");
    return -1;
  }
  int myID=MACtoID(myMAC,devices,numDevices);
  if (myID == -1){
    Serial.print("This MAC is not in the registry: ");
    Serial.println(WiFi.macAddress());
    return -1;
  }
  //sets self to online
  selfID= myID;
  deviceOnline[myID] = true;
  lastUpdate[myID] = millis();

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return -1;
  }

  //esp_now_get_version(&myVersion);
  //esp_now_peer_info_t peerInfo={};
  esp_now_register_send_cb(OnDataSent);
  esp_now_register_recv_cb(OnDataRecv);

  esp_now_peer_info_t peerInfo = {};
  peerInfo.channel = 0;              // 0 = current channel
  peerInfo.ifidx   = WIFI_IF_STA;    // always use the station interface
  peerInfo.encrypt = false;
  
  for (int p = 0; p<numDevices;p++){
    if(p!=myID){
      //register peer
      memcpy(peerInfo.peer_addr, devices[p], 6);
      //add peer
      if (esp_now_add_peer(&peerInfo) != ESP_OK){
      Serial.print("Failed to add peer: ");
      Serial.println(p);
  }
    }
    
  }
  //Fills the Signal strength file with -127 so that it appears to be incredibly far away
  for(int i = 0; i < M2M_MAX_DEVICES; i++){
    deviceRSSI[i] = -127;
  }


  return myID;
}

//checks to see if there are any new messages.
//should store the previous message in storage and if there is nothing new out it should send out the previous values
//Currently String, subject to change
//Need to figure out what format is going to work best, it should probably output a String with the values from the protocol and let another module do the actaul processing

//motor 1 is, motor 2 is, motor 3 is, motor 4 is, send_devs is an array of device IDs that are getting the message sent to them
void nowUpdate(
  int myID,
  int motor_1,
  int motor_2,
  int motor_3,
  int motor_4,
  int motor_5,
  int send_IDS[],
  int send_count){

  myData.sender_ID=myID;
  myData.motor_1=motor_1;
  myData.motor_2=motor_2;
  myData.motor_3=motor_3;
  myData.motor_4=motor_4;
  myData.motor_5=motor_5;
  myData.timestamp=millis();

  //loop that sends messages
  for (int i = 0; i<send_count;i++){
    int id = send_IDS[i];

    if(id < 0 || id >= numDevices || id == myID){
      continue;
    }

    //send message
    esp_err_t result = esp_now_send(devices[id], (uint8_t *) &myData, sizeof(myData));
    if (result == ESP_OK) {
      Serial.print("Sent with success to:");
      Serial.println(id);
    }
    else {
      Serial.print("Error sending the data");
      Serial.println(id);
  }

  }
}

void checkOnlineStatus(){
    for(int id=0; id<numDevices; id++){

      if (id == selfID){ //we are always online
        continue;
      }
      if(millis() - lastUpdate[id] > 5000) {
          deviceOnline[id] = false;
          //when a device goes offline set it back to the default value
          deviceRSSI[id] = -127;
      }
    }
}

bool nowIsFresh(int deviceID, unsigned long maxAgeMs) {
  if (deviceID < 0 || deviceID >= numDevices) {
    return false;
  }

  if (!deviceOnline[deviceID]) {
    return false;
  }

  return millis() - lastUpdate[deviceID] <= maxAgeMs;
}

//(Optional) have a function that runs evey once in a whilethat finds all the nearby devices and only sends out pings to them rather than the whole fleet

int nowDeviceCount() { return numDevices; }

int nowGetOtherID(int myID) {
    for (int i = 0; i < numDevices; i++) {
        if (i != myID) return i;
    }
    return -1;
}
//Returns the Signal strength of the last message recivecd from the speecificed id
int nowGetRSSI(int deviceID)
{
    if(deviceID < 0 || deviceID >= numDevices)
    {
        return -127;
    }

    return deviceRSSI[deviceID];
}

//Helper functions

bool readMacAddress(uint8_t mac[6])
{
    return esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK;
}
//takes the mac address and converts it into a device ID. may return -1 if the MAC is unregistered
int MACtoID(const uint8_t MAC[6], const uint8_t devs[][6], int count) {
    for (int i = 0; i < count; i++) {
        if (memcmp(devs[i], MAC, 6) == 0) return i;
    }
    return -1;
}

#include "M2M_Communication.h"
#include <WiFi.h>

//This is where the actions of the funcitons happpens.
//This file should be exclusively fuctions, no startup or loop
//All funcitons here should be called by their name in the .h file of the same name

//Make sure to add this to the main file
/*
#include <WiFi.h>
#include <esp_wifi.h>
*/

//defines type of struct for messages
/*  typedef struct struct_message{
    uint8_t sender_ID;
    int motor_1;
    int motor_2;
    int motor_3;
    int motor_4;
    int motor_5;
    uint32_t timestamp;
  } struct_message;
  struct_message myData;
  */

// defines the devices and their IDs
static uint8_t devices[][6] = {
    {0x58,0x2A,0xBD,0x7D,0xDB,0x9C},
    {0x58,0x2A,0xBD,0x74,0x52,0x08}
};
static int numDevices= sizeof(devices)/sizeof(devices[0]);

//array storing the most recent message from each possible device
struct_message deviceState[M2M_MAX_DEVICES];
//bool describing whether a given device is online
bool deviceOnline[M2M_MAX_DEVICES] = {};
//when that device was last updated
unsigned long lastUpdate[M2M_MAX_DEVICES]   = {};
//the distance to each device
//int deviceDistance[M2M_MAX_DEVICES];
//The Signal Strenth of the last message from each device, default value of -127
int deviceRSSI[M2M_MAX_DEVICES] = {};

static int selfID = -1;
static struct_message myData;

//checks if the signatures have changed
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
static void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len)
#else
static void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len)
#endif
{
  if (len != (int)sizeof(struct_message)) return;   // reject wrong-size packets

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  if (info == nullptr) return;
  int actualID = MACtoID(info->src_addr, devices, numDevices);
#else
  if (mac == nullptr) return;
  int actualID = MACtoID(mac, devices, numDevices);
#endif

  if (actualID < 0) return;                         // unregistered sender

  struct_message msg;
  memcpy(&msg, incomingData, sizeof(msg));

  if (msg.sender_ID != actualID) return;            // ID doesn't match MAC

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  if (info->rx_ctrl) {
    deviceRSSI[actualID] = info->rx_ctrl->rssi;
  }
#endif

  deviceState[actualID]  = msg;
  deviceOnline[actualID] = true;
  lastUpdate[actualID]   = millis();
}


//runs the setup code for esp now and establishes variables like setup uaually does
//should hold that a list that will be hardcoded for the MAC address and the device names of each. Maybe make it pull from a file called something like DeviceMacRegistry that is a CSV with the macs and device ids
//needs to find the devices MAC address, establish which device that means it is, and start communicating to the others
//returns the devices ID
int nowSetup(){
  //Variables that define devices and device ids. device ID is automatically assigned as the index in the array of the MAC
  //enables WIFI
  wifi_mode_t mode;
  esp_wifi_get_mode(&mode);
  if (mode == WIFI_MODE_NULL) {
    WiFi.mode(WIFI_STA);
  }
  else if (mode == WIFI_MODE_AP) {
    WiFi.mode(WIFI_AP_STA);
  }
  
  // finds mac address
  uint8_t myMAC[6];
  if (!readMacAddress(myMAC))
  {
    Serial.println("Failed to read MAC");
    return -1;
  }
  int myID=MACtoID(myMAC,devices,numDevices);
  if (myID == -1){
    Serial.print("This MAC is not in the registry: ");
    Serial.println(WiFi.macAddress());
    return -1;
  }
  //sets self to online
  selfID= myID;
  deviceOnline[myID] = true;
  lastUpdate[myID] = millis();

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return -1;
  }

  //esp_now_get_version(&myVersion);
  //esp_now_peer_info_t peerInfo={};
  esp_now_register_send_cb(OnDataSent);
  esp_now_register_recv_cb(OnDataRecv);

  esp_now_peer_info_t peerInfo = {};
  peerInfo.channel = 0;              // 0 = current channel
  peerInfo.ifidx   = WIFI_IF_STA;    // always use the station interface
  peerInfo.encrypt = false;
  
  for (int p = 0; p<numDevices;p++){
    if(p!=myID){
      //register peer
      memcpy(peerInfo.peer_addr, devices[p], 6);
      //add peer
      if (esp_now_add_peer(&peerInfo) != ESP_OK){
      Serial.print("Failed to add peer: ");
      Serial.println(p);
  }
    }
    
  }
  //Fills the Signal strength file with -127 so that it appears to be incredibly far away
  for(int i = 0; i < M2M_MAX_DEVICES; i++){
    deviceRSSI[i] = -127;
  }


  return myID;
}

//checks to see if there are any new messages.
//should store the previous message in storage and if there is nothing new out it should send out the previous values
//Currently String, subject to change
//Need to figure out what format is going to work best, it should probably output a String with the values from the protocol and let another module do the actaul processing

//motor 1 is, motor 2 is, motor 3 is, motor 4 is, send_devs is an array of device IDs that are getting the message sent to them
void nowUpdate(
  int myID,
  int motor_1,
  int motor_2,
  int motor_3,
  int motor_4,
  int motor_5,
  int send_IDS[],
  int send_count){

  myData.sender_ID=myID;
  myData.motor_1=motor_1;
  myData.motor_2=motor_2;
  myData.motor_3=motor_3;
  myData.motor_4=motor_4;
  myData.motor_5=motor_5;
  myData.timestamp=millis();

  //loop that sends messages
  for (int i = 0; i<send_count;i++){
    int id = send_IDS[i];

    if(id < 0 || id >= numDevices || id == myID){
      continue;
    }

    //send message
    esp_err_t result = esp_now_send(devices[id], (uint8_t *) &myData, sizeof(myData));
    if (result == ESP_OK) {
      Serial.print("Sent with success to:");
      Serial.println(id);
    }
    else {
      Serial.print("Error sending the data");
      Serial.println(id);
  }

  }
}

void checkOnlineStatus(){
    for(int id=0; id<numDevices; id++){

      if (id == selfID){ //we are always online
        continue;
      }
      if(millis() - lastUpdate[id] > 5000) {
          deviceOnline[id] = false;
          //when a device goes offline set it back to the default value
          deviceRSSI[id] = -127;
      }
    }
}

bool nowIsFresh(int deviceID, unsigned long maxAgeMs) {
  if (deviceID < 0 || deviceID >= numDevices) {
    return false;
  }

  if (!deviceOnline[deviceID]) {
    return false;
  }

  return millis() - lastUpdate[deviceID] <= maxAgeMs;
}

//(Optional) have a function that runs evey once in a whilethat finds all the nearby devices and only sends out pings to them rather than the whole fleet

int nowDeviceCount() { return numDevices; }

int nowGetOtherID(int myID) {
    for (int i = 0; i < numDevices; i++) {
        if (i != myID) return i;
    }
    return -1;
}
//Returns the Signal strength of the last message recivecd from the speecificed id
int nowGetRSSI(int deviceID)
{
    if(deviceID < 0 || deviceID >= numDevices)
    {
        return -127;
    }

    return deviceRSSI[deviceID];
}

//Helper functions

bool readMacAddress(uint8_t mac[6])
{
    return esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK;
}
//takes the mac address and converts it into a device ID. may return -1 if the MAC is unregistered
int MACtoID(const uint8_t MAC[6], const uint8_t devs[][6], int count) {
    for (int i = 0; i < count; i++) {
        if (memcmp(devs[i], MAC, 6) == 0) return i;
    }
    return -1;
}

