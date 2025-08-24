#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <HX711_ADC.h>
#include <Fuzzy.h>

// LCD Setup
LiquidCrystal_I2C lcd(0x27, 20, 4);

// DHT22 Setup
#define DHTPIN 2
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// HX711_ADC Setup
const int HX711_DOUT = 3;
const int HX711_SCK = 4; 
HX711_ADC LoadCell(HX711_DOUT, HX711_SCK);
float berat = 0.0;
float faktorKalibrasi = 1048.0;

// Relay Pins
#define RELAY_PIN1 5
#define RELAY_PIN2 6

// Variabel Sensor
float suhu, kelembaban;
float suhuKalibrasi, kelembabanKalibrasi;

// Timer tanpa delay
unsigned long lastUpdateTime = 0;
const unsigned long updateInterval = 500;

void setup() {
  Serial.begin(9600);
  Serial.println("Alat Pengering Biji Kakao dengan Kalibrasi");

  // Header untuk Serial Plotter
  Serial.println("Suhu\tKelembaban\tBerat\tHeater\tFan");

  dht.begin();
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Tunggu Sensor...");

  pinMode(RELAY_PIN1, OUTPUT);
  pinMode(RELAY_PIN2, OUTPUT);
  digitalWrite(RELAY_PIN1, LOW);
  digitalWrite(RELAY_PIN2, LOW);

  LoadCell.begin();
  LoadCell.start(2000);
  LoadCell.setCalFactor(faktorKalibrasi);

  lcd.clear();
}

float fuzzyMF(float x, float a, float b, float c) {
  if (x <= a || x >= c || a == b || b == c) return 0;
  else if (x == b) return 1;
  else if (x > a && x < b) return (x - a) / (b - a);
  else return (c - x) / (c - b);
}

void loop() {
  unsigned long currentTime = millis();
  if (currentTime - lastUpdateTime < updateInterval) return;
  lastUpdateTime = currentTime;

  kelembaban = dht.readHumidity();
  suhu = dht.readTemperature();

  if (isnan(suhu) || isnan(kelembaban)) {
    Serial.println("Gagal membaca DHT22!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Error DHT22");
    return;
  }

  suhuKalibrasi = 0.9849 * suhu + 0.4584;
  kelembabanKalibrasi = 0.9728 * kelembaban + 1.366;

  LoadCell.update();
  berat = LoadCell.getData();
  if (berat < 1) berat = 0;

  Serial.print("Suhu: "); Serial.print(suhuKalibrasi, 1);
  Serial.print(" C | H: "); Serial.print(kelembabanKalibrasi, 1);
  Serial.print(" % | Berat: "); Serial.print(berat, 2); Serial.println(" g");

  lcd.setCursor(2, 0); lcd.print(" Pengering Kakao ");
  lcd.setCursor(0, 1); lcd.print("T:"); lcd.print(suhuKalibrasi, 1); lcd.print("C ");
  lcd.setCursor(0, 3); lcd.print("W:      ");
  lcd.setCursor(2, 3); lcd.print(berat, 1); lcd.print("g ");
  lcd.setCursor(0, 2); lcd.print("H:"); lcd.print(kelembabanKalibrasi, 1); lcd.print("% ");

  // ===== Fuzzy Sugeno =====
  float mu_normal   = fuzzyMF(suhuKalibrasi, 0, 20, 35);
  float mu_hangat   = fuzzyMF(suhuKalibrasi, 30, 40, 50);
  float mu_optimal  = fuzzyMF(suhuKalibrasi, 45, 55, 60);

  float mu_lembab   = fuzzyMF(kelembabanKalibrasi, 30, 45, 50);
  float mu_basah    = fuzzyMF(kelembabanKalibrasi, 45, 55, 100);
  float mu_kering   = fuzzyMF(kelembabanKalibrasi, 0, 20, 35);

  float mu_ringan   = fuzzyMF(berat, 0, 75, 105);
  float mu_sedang   = fuzzyMF(berat, 100, 125, 150);
  float mu_berat    = fuzzyMF(berat, 145, 180, 220);

  float alpha[27], heater[27], fan[27];

  alpha[0]  = min(mu_normal, min(mu_lembab, mu_berat));    heater[0]  = 1; fan[0]  = 0;
  alpha[1]  = min(mu_normal, min(mu_lembab, mu_sedang));   heater[1]  = 1; fan[1]  = 0;
  alpha[2]  = min(mu_normal, min(mu_lembab, mu_ringan));   heater[2]  = 1; fan[2]  = 0;
  alpha[3]  = min(mu_normal, min(mu_basah, mu_berat));     heater[3]  = 1; fan[3]  = 0;
  alpha[4]  = min(mu_normal, min(mu_basah, mu_sedang));    heater[4]  = 1; fan[4]  = 0;
  alpha[5]  = min(mu_normal, min(mu_basah, mu_ringan));    heater[5]  = 1; fan[5]  = 0;
  alpha[6]  = min(mu_normal, min(mu_kering, mu_berat));    heater[6]  = 0; fan[6]  = 1;
  alpha[7]  = min(mu_normal, min(mu_kering, mu_sedang));   heater[7]  = 0; fan[7]  = 1;
  alpha[8]  = min(mu_normal, min(mu_kering, mu_ringan));   heater[8]  = 0; fan[8]  = 1;

  alpha[9]  = min(mu_hangat, min(mu_lembab, mu_berat));    heater[9]  = 1; fan[9]  = 0;
  alpha[10] = min(mu_hangat, min(mu_lembab, mu_sedang));   heater[10] = 1; fan[10] = 0;
  alpha[11] = min(mu_hangat, min(mu_lembab, mu_ringan));   heater[11] = 1; fan[11] = 0;
  alpha[12] = min(mu_hangat, min(mu_basah, mu_berat));     heater[12] = 1; fan[12] = 0;
  alpha[13] = min(mu_hangat, min(mu_basah, mu_sedang));    heater[13] = 1; fan[13] = 0;
  alpha[14] = min(mu_hangat, min(mu_basah, mu_ringan));    heater[14] = 1; fan[14] = 0;
  alpha[15] = min(mu_hangat, min(mu_kering, mu_berat));    heater[15] = 0; fan[15] = 1;
  alpha[16] = min(mu_hangat, min(mu_kering, mu_sedang));   heater[16] = 0; fan[16] = 1;
  alpha[17] = min(mu_hangat, min(mu_kering, mu_ringan));   heater[17] = 0; fan[17] = 1;

  alpha[18] = min(mu_optimal, min(mu_lembab, mu_berat));   heater[18] = 1; fan[18] = 1;
  alpha[19] = min(mu_optimal, min(mu_lembab, mu_sedang));  heater[19] = 1; fan[19] = 1;
  alpha[20] = min(mu_optimal, min(mu_lembab, mu_ringan));  heater[20] = 1; fan[20] = 1;
  alpha[21] = min(mu_optimal, min(mu_basah, mu_berat));    heater[21] = 1; fan[21] = 1;
  alpha[22] = min(mu_optimal, min(mu_basah, mu_sedang));   heater[22] = 1; fan[22] = 1;
  alpha[23] = min(mu_optimal, min(mu_basah, mu_ringan));   heater[23] = 1; fan[23] = 1;
  alpha[24] = min(mu_optimal, min(mu_kering, mu_berat));   heater[24] = 0; fan[24] = 1;
  alpha[25] = min(mu_optimal, min(mu_kering, mu_sedang));  heater[25] = 0; fan[25] = 1;
  alpha[26] = min(mu_optimal, min(mu_kering, mu_ringan));  heater[26] = 0; fan[26] = 1;

  float sumAlphaHeater = 0, sumAlphaFan = 0;
  float sumAlphaZHeater = 0, sumAlphaZFan = 0;

  for (int i = 0; i < 27; i++) {
    sumAlphaHeater += alpha[i];
    sumAlphaFan += alpha[i];
    sumAlphaZHeater += alpha[i] * heater[i];
    sumAlphaZFan += alpha[i] * fan[i];
  }

  float zHeater = (sumAlphaHeater == 0) ? 0 : sumAlphaZHeater / sumAlphaHeater;
  float zFan = (sumAlphaFan == 0) ? 0 : sumAlphaZFan / sumAlphaFan;

  if (zHeater >= 0.5) {
    digitalWrite(RELAY_PIN1, HIGH);
    lcd.setCursor(11, 1); lcd.print("Heat: ON ");
    Serial.print(" | Heater: ON ");
  } else {
    digitalWrite(RELAY_PIN1, LOW);
    lcd.setCursor(11, 1); lcd.print("Heat: OFF");
    Serial.print(" | Heater: OFF");
  }

  if (zFan >= 0.5) {
    digitalWrite(RELAY_PIN2, HIGH);
    lcd.setCursor(11, 2); lcd.print("Fan: ON ");
    Serial.print(" | Fan: ON ");
  } else {
    digitalWrite(RELAY_PIN2, LOW);
    lcd.setCursor(11, 2); lcd.print("Fan: OFF");
    Serial.print(" | Fan: OFF");
  }

  Serial.println();

  // Output untuk Serial Plotter
  Serial.print(suhuKalibrasi); Serial.print("\t");
  Serial.print(kelembabanKalibrasi); Serial.print("\t");
  Serial.print(berat); Serial.print("\t");
  Serial.print(zHeater); Serial.print("\t");
  Serial.println(zFan);
}
