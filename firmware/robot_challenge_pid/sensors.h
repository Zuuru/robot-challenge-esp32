#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>

void initSensors();

// 3x Sensor Garis Analog (TCRT5000)
int  bacaA(int i);
void bacaGelap(float g[3]);
bool garisTerlihat();
void updateSisi(const float g[3]);

// 2x Sensor Ultrasonik (HC-SR04 Depan & Kiri)
float bacaJarak(int trig, int echo, unsigned long timeoutUs);
float bacaJarakEMA(int trig, int echo, float prevVal, unsigned long timeoutUs);
bool  cekObstacleDepan(unsigned long now);
void  updateSensorWall();

#endif
