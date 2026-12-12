//This is the header that is going to be called in the main code block like a library
//It is where funciton names should be defined and will refrence M2M_Communication.cpp

#ifndef M2M_COMMUNICATION_H
#define M2M_COMMUNICATION_H

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#define M2M_MAX_DEVICES 20

// Message structure
typedef struct struct_message {
    uint8_t sender_ID;
    int motor_1;
    int motor_2;
    int motor_3;
    int motor_4;
    int motor_5;
    uint32_t timestamp;
} struct_message;

// Global state arrays
extern struct_message deviceState[M2M_MAX_DEVICES];
extern bool           deviceOnline[M2M_MAX_DEVICES];
extern unsigned long  lastUpdate[M2M_MAX_DEVICES];

// Main interface functions
int nowSetup();

void nowUpdate(
    int myID,
    int motor_1,
    int motor_2,
    int motor_3,
    int motor_4,
    int motor_5,
    int send_IDS[],
    int send_count
);

//marks devices as offline if they havent responded for 5 sec
void checkOnlineStatus();

//the number of devices in the registry
int nowDeviceCount();

//returns the id of
//  the first device that is not my own id
int nowGetOtherID(int myID);

//Returns the Signal strength (dBm) of the last message recivecd from the speecificed id
int nowGetRSSI(int deviceID);

// checks if the recent rssi signal received was fresh or not
bool nowIsFresh(int deviceID, unsigned long maxAgeMs);

// Helper functions
bool readMacAddress(uint8_t mac[6]);

int MACtoID(
    const uint8_t MAC[6],
    const uint8_t devices[][6],
    int numDevices
);

#endif
//This is the header that is going to be called in the main code block like a library
//It is where funciton names should be defined and will refrence M2M_Communication.cpp

#ifndef M2M_COMMUNICATION_H
#define M2M_COMMUNICATION_H

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#define M2M_MAX_DEVICES 20

// Message structure
typedef struct struct_message {
    uint8_t sender_ID;
    int motor_1;
    int motor_2;
    int motor_3;
    int motor_4;
    int motor_5;
    uint32_t timestamp;
} struct_message;

// Global state arrays
extern struct_message deviceState[M2M_MAX_DEVICES];
extern bool           deviceOnline[M2M_MAX_DEVICES];
extern unsigned long  lastUpdate[M2M_MAX_DEVICES];

// Main interface functions
int nowSetup();

void nowUpdate(
    int myID,
    int motor_1,
    int motor_2,
    int motor_3,
    int motor_4,
    int motor_5,
    int send_IDS[],
    int send_count
);

//marks devices as offline if they havent responded for 5 sec
void checkOnlineStatus();

//the number of devices in the registry
int nowDeviceCount();

//returns the id of
//  the first device that is not my own id
int nowGetOtherID(int myID);

//Returns the Signal strength (dBm) of the last message recivecd from the speecificed id
int nowGetRSSI(int deviceID);

// checks if the recent rssi signal received was fresh or not
bool nowIsFresh(int deviceID, unsigned long maxAgeMs);

// Helper functions
bool readMacAddress(uint8_t mac[6]);

int MACtoID(
    const uint8_t MAC[6],
    const uint8_t devices[][6],
    int numDevices
);

#endif
