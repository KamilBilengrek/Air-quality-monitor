#include <WiFi.h>
#include <DHT.h>
#include <Adafruit_SGP30.h>
#include <ThingSpeak.h>  // cloud
#include <LiquidCrystal.h>
#include <SPI.h>

// pin defines
#define LCD_RS 15
#define LCD_RW 13
#define LCD_ENABLE 12
#define LCD_DB0 14
#define LCD_DB1 27
#define LCD_DB2 26
#define LCD_DB3 25
#define LCD_DB4 33
#define LCD_DB5 32
#define LCD_DB6 5
#define LCD_DB7 19

#define DHT_DATA 16
#define DHTTYPE DHT22

#define SGP_SDA 21
#define SGP_SCL 22

#define LCD_COLS 20
#define LCD_ROWS 4

// timer loop counting
int tmr_cnt = 0;

unsigned long int currMillis = 0;
unsigned long int startMillis = 0;
int timer = 1000;

SPIClass *hspi = NULL;  // gpio12
DHT dht22(DHT_DATA, DHTTYPE);
Adafruit_SGP30 sgp30;
LiquidCrystal lcd(LCD_RS, LCD_ENABLE, LCD_DB4, LCD_DB5, LCD_DB6, LCD_DB7);

// WiFi connectivity and cloud support
const char *api = "";
const char *ssid = "";
const char *pass = "";
const char *server = "api.thingspeak.com";
WiFiClient client;

uint32_t getAbsoluteHumidity(float temperature, float humidity) {
  // from sgp30 note
  const float absoluteHumidity = 216.7f * ((humidity / 100.0f) * 6.112f * exp((17.62f * temperature) / (243.12f + temperature)) / (273.15f + temperature));  // [g/m^3]
  const uint32_t absoluteHumidityScaled = static_cast<uint32_t>(1000.0f * absoluteHumidity);                                                                 // [mg/m^3]
  return absoluteHumidityScaled;
}

void setup() {
  startMillis = millis();
  Serial.begin(115200);
  // setting gpio 12 as output
  hspi = new SPIClass(HSPI);
  hspi->begin();
  pinMode(hspi->pinSS(), OUTPUT);

  Wire.begin();
  dht22.begin();
  sgp30.begin();
  sgp30.IAQinit();
  WiFi.begin(ssid, pass);
  lcd.begin(LCD_COLS, LCD_ROWS);
  ThingSpeak.begin(client);
}

void loop() {
  currMillis = millis();

  if (currMillis - startMillis >= timer) {
    tmr_cnt++;

    if (WiFi.status() == WL_CONNECTED) {
      lcd.setCursor(0, 3);
      lcd.print("WiFi: OK    ");
    } else {
      lcd.setCursor(0, 3);
      lcd.print("WiFi: NIE OK");
    }

    int temperature = dht22.readTemperature();
    int humidity = dht22.readHumidity();

    sgp30.setHumidity(getAbsoluteHumidity(temperature, humidity));

    sgp30.IAQmeasure();

    int VOC = sgp30.TVOC;
    int CO2 = sgp30.eCO2;

    // air quality
    String quality = "";

    if (VOC < 200) {
      quality = "bardzo dobry";
    } else if (VOC >= 200 && VOC < 500) {
      quality = "dobry       ";
    } else if (VOC >= 500 && VOC < 1000) {
      quality = "umiarkowany ";
    } else if (VOC >= 1000 && VOC < 3000) {
      quality = "zly         ";
    } else {
      quality = "bardzo zly  ";
    }

    lcd.setCursor(0, 0);
    lcd.print("T: " + String(temperature) + char(223) + "C");
    lcd.setCursor(8, 0);
    lcd.print("VOC: " + String(VOC) + "ppb");
    lcd.setCursor(0, 1);
    lcd.print("RH: " + String(humidity) + "%");
    lcd.setCursor(8, 1);
    lcd.print("CO2: " + String(CO2) + "ppm");
    lcd.setCursor(0, 2);
    lcd.print("Stan: " + quality);

    // send data to cloud every 15 seconds
    if (tmr_cnt > 15) {
      ThingSpeak.setField(1, temperature);
      ThingSpeak.setField(2, humidity);
      ThingSpeak.setField(3, VOC);
      ThingSpeak.setField(4, CO2);

      ThingSpeak.writeFields(1, api);
      tmr_cnt = 0;
    }

    client.stop();
    startMillis = currMillis();
  }
}