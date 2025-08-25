/*
Программа управления форточками теплицы
Используются концевики нормальнозамкнутые, при срабатывании концевика на пинах ESP появляется логический 0.
Концевики первой форточки подключены к пинам D5 (форточка открыта) и D6 (форточка закрыта).
Концевики второй форточки подключены к пинам D1 (форточка открыта) и D2 (форточка закрыта).
Приводы форточек подключены к пинам RX и TX. Для их нормальной работы после загрузки МК пины инициализируются как GPIO подробнее 
https://esp8266.com/wiki/doku.php?id=esp8266_gpio_pin_allocations#pin_functions
Приводы включаются через реле при подаче логического 0 на управляющие пины модуля реле

Возможно изза переназначения пинов RX TX прошивка МК возможна только после переустановки драйверов (возможно на другом компе будет работать подругому)

Использованые библиотеки
Blynk by Volodymyr Shymanskyy ver 1.0.1
OneWire by Jim Studt ver 2.3.8
DallasTemperature by Miles Burton ver 4.0.3
*/
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include "BlynkSimpleEsp8266.h"
#include <OneWire.h>
#include <DallasTemperature.h>

//Назначаем пины для концевиков, моторов и DS18B20 
#define ONE_WIRE_BUS D7
#define FORTMOTOR_A 1
#define FORTMOTOR_B 3

#define KONZ_A_1 D5
#define KONZ_A_2 D6 
#define KONZ_B_1 D1 
#define KONZ_B_2 D2

//Определяем температуру при которой будут открываться и закрываться форточки
#define TEMP_HIGH 27.0
#define TEMP_LOW 26.0

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature DS18B20(&oneWire);
BlynkTimer timer;

//Поля для ввода токена блинк, названия вайфая и пароля
const char* auth = "****";// Заменить на свой
const char* ssid = "****";// Заменить на свой
const char* pass = "****";// Заменить на свой

//Переменная в которой хранится значение с температуры с датчика и флаг инициализации пинов
float temp;
bool pinInit = false; // флаг инициализации портов после загрузки мк (не факт что он нужен)
bool errorFlag_A1 = false; // флаги ошибки концевиков форточек
bool errorFlag_A2 = false;
bool errorFlag_B1 = false;
bool errorFlag_B2 = false;
unsigned int fortTimeout_A = 20000; //20с таймаут для открытия/закрытия форточки
unsigned int fortTimeout_B = 20000;
unsigned int startA;
unsigned int startB;
unsigned int myWiFiTimeout    =  3200;  //  3.2c таймаут коннекта WIFI 
unsigned int myServerTimeout  =  3500;  //  3.5с таймаут коннекта к серверу

void setup()
{
  DS18B20.begin();
  timer.setInterval(1000L, getSendData); // функция getSendData каждую 1с
  timer.setInterval(25000L, checkBlynk); // функция ReconnectBlynk каждые 25с

  unsigned long startWiFi = millis();
  WiFi.begin(ssid, pass);
  while (WiFi.status() != WL_CONNECTED){
    delay(500);
    if(millis() > startWiFi + myWiFiTimeout){
      break;
    }       
  }
  Blynk.config(auth, "blynk.su", 8080);
  checkBlynk();
}

void loop()
{
  if(!pinInit){
    initialisation();// инициализируем пины после загрузки МК
    pinInit = true;
  }

  if(WiFi.status() == WL_CONNECTED){
    Blynk.run();
  }
  
  timer.run();
  
  DS18B20.requestTemperatures();
  temp = DS18B20.getTempCByIndex(0);
  checkTemp(temp);
}

void getSendData()
{
  DS18B20.requestTemperatures();
  temp = DS18B20.getTempCByIndex(0);

  if(WiFi.status() == WL_CONNECTED){
    Blynk.virtualWrite(V1, temp); //вывод данных о температуре на виртуальный пин V1
    konzCondition();
  }
}

void checkTemp(float temp){
  if(temp >= TEMP_HIGH){//если температура выше/ниже установленной
    openFortA();
    openFortB();
  }
  if(temp <= TEMP_LOW){
    closeFortA();
    closeFortB();
  }
}

void openFortA(){// функция открытия форточки
  if (!errorFlag_A1){
    if(digitalRead(KONZ_A_1) == 0){
      if(startA == 0){
        startA = millis();
      }
      digitalWrite(FORTMOTOR_A, LOW);
      if (millis() - startA > fortTimeout_A){ // если с момента включения мотора прошло больше чем 20с, то выключаем мотор включаем флаг ошибки
        digitalWrite(FORTMOTOR_A, HIGH);
        if(WiFi.status() == WL_CONNECTED){
          Blynk.virtualWrite(V31, 255); //включаем виртуальный светодиод ошибки форточки
        }
        errorFlag_A1 = true;
        startA = 0;
      }
    } else {
      digitalWrite(FORTMOTOR_A, HIGH);
      startA = 0;
    }
  }
}

void openFortB(){
  if (!errorFlag_B1){
    if(digitalRead(KONZ_B_1) == 0){
      if(startB == 0){
        startB = millis();
      }
      digitalWrite(FORTMOTOR_B, LOW);
      if (millis() - startB > fortTimeout_B){ // если с момента включения мотора прошло больше чем 20с, то выключаем мотор включаем флаг ошибки
        digitalWrite(FORTMOTOR_B, HIGH);
        if(WiFi.status() == WL_CONNECTED){
          Blynk.virtualWrite(V41, 255); //включаем виртуальный светодиод ошибки форточки
        }
        errorFlag_B1 = true;
        startB = 0;
      }
    } else {
      digitalWrite(FORTMOTOR_B, HIGH);
      startB = 0;
    }
  }
}

void closeFortA(){// функция закрытия форточки
  if (!errorFlag_A2){
    if(digitalRead(KONZ_A_2) == 0){
      if(startA == 0){
        startA = millis();
      }
      digitalWrite(FORTMOTOR_A, LOW);
      if (millis() - startA > fortTimeout_A){ // если с момента включения мотора прошло больше чем 20с, то выключаем мотор включаем флаг ошибки
        digitalWrite(FORTMOTOR_A, HIGH);
        if(WiFi.status() == WL_CONNECTED){
          Blynk.virtualWrite(V32, 255); //включаем виртуальный светодиод ошибки форточки
        }
        errorFlag_A2 = true;
        startA = 0;
      }
    } else {
      digitalWrite(FORTMOTOR_A, HIGH);
      startA = 0;
    }
  }
}

void closeFortB(){
  if (!errorFlag_B1){
    if(digitalRead(KONZ_B_2) == 0){
      if(startB == 0){
        startB = millis();
      }
      digitalWrite(FORTMOTOR_B, LOW);
      if (millis() - startB > fortTimeout_B){ // если с момента включения мотора прошло больше чем 20с, то выключаем мотор включаем флаг ошибки
        digitalWrite(FORTMOTOR_B, HIGH);
        if(WiFi.status() == WL_CONNECTED){
          Blynk.virtualWrite(V42, 255); //включаем виртуальный светодиод ошибки форточки
        }
        errorFlag_B2 = true;
        startB = 0;
      }
    } else {
      digitalWrite(FORTMOTOR_B, HIGH);
      startB = 0;
    }
  }
}

void konzCondition(){//отправка состояния концевиков, если концевик замкнут(ненажат) то на пине +3.3в (лог 1), если разомкнут (нажат) то 0в (лог 0)
  Blynk.virtualWrite(V10, digitalRead(KONZ_A_1)*255);
  Blynk.virtualWrite(V11, digitalRead(KONZ_A_2)*255);
  Blynk.virtualWrite(V20, digitalRead(KONZ_B_1)*255);
  Blynk.virtualWrite(V21, digitalRead(KONZ_B_2)*255);
}

void initialisation(){//Конфигурация портов вынесена отдельной функцией для того чтобы порты инициализировались после загрузки контроллера
  pinMode(FORTMOTOR_A, FUNCTION_3);//эта штука чтобы можно было использовать порты RX TX на вемосе как GPIO
  pinMode(FORTMOTOR_A, OUTPUT);//конфигурация портов мотора и концевиков первой форточки
  digitalWrite(FORTMOTOR_A, HIGH);
  pinMode(KONZ_A_1, INPUT);
  pinMode(KONZ_A_2, INPUT);

  pinMode(FORTMOTOR_B, FUNCTION_3);
  pinMode(FORTMOTOR_B, OUTPUT);//конфигурация портов мотора и концевиков второй форточки
  digitalWrite(FORTMOTOR_B, HIGH);
  pinMode(KONZ_B_1, INPUT);
  pinMode(KONZ_B_2, INPUT);
}

void connectToWIFI_BLYNK(){
  Blynk.begin(auth, ssid, pass, "blynk.su", 8080); // 8080 или 9443
}

void ReconnectBlynk(void){
  if(!Blynk.connected()){
    WiFi.begin();
    Blynk.config(auth, "blynk.su", 8080);
    Blynk.connect();
  }
}

void checkBlynk() {
  if (WiFi.status() == WL_CONNECTED)  
  {
    unsigned long startConnecting = millis();    
    while(!Blynk.connected()){
      Blynk.connect();  
      if(millis() > startConnecting + myServerTimeout){
        Serial.print("Unable to connect to server. ");
        break;
      }
    }
  }
  if (WiFi.status() != 3) {
    unsigned long startWiFi = millis();
    WiFi.begin(ssid, pass);
    while (WiFi.status() != WL_CONNECTED){
      delay(500);
      if(millis() > startWiFi + myWiFiTimeout){
        break;
      }       
    }
  } 
}
