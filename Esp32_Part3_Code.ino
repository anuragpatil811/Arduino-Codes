/*
 @ YouTube | Tech at Home
 @ ESP32 WiFi Connection
 @ Tutorial video link: https://youtu.be/y14YKa9IrSg
*/

#include "WiFi.h"
 
const char* ssid="Galaxy A22 5G4862";          //Hotspot Name
const char* password="lezc4808";     //Password
 
void setup() {
 
  Serial.begin(115200);
 
  pinMode(2, OUTPUT);

  WiFi.begin(ssid, password);
 
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.println("Connecting to WiFi..");
    digitalWrite(2, LOW);
  }
 
  Serial.println("");
  Serial.println("WiFi connected.");
  digitalWrite(2, HIGH);
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP()); //show ip address
}
 
void loop() 
{
  if(WiFi.status() != WL_CONNECTED)
  {
    digitalWrite(2, LOW);
    Serial.println("WiFi Disconnected.");
  }
}
