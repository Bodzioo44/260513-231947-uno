#include <Arduino.h>

#include <SPI.h>
#include <RF24.h>
#include <Wire.h>

#include "MyCompass.h"
#include "MyMPU6050.h"
#include "MyBMP180.h"
#include "MyDisplay.h"

#include "wiring_private.h"

#include "UTILS.h"



MyMPU6050 mpu;
MyCompass compass;
MyBMP180 bmp;

TwoWire myWire(
  &sercom0, 
  4,  // SDA A3
  5   // SCL A4
);

SPIClassSAMD mySPI(
    &sercom1,
    12,  // MISO
    13,  // SCK
    11,  // MOSI
    SPI_PAD_0_SCK_1,
    SERCOM_RX_PAD_3
);

MyDisplay display = MyDisplay(mySPI);

// SPIClassSAMD mySPI(&sercom1, 12, 13, 11, SPI_PAD_0_SCK_1, SERCOM_RX_PAD_3);
// SPIClass mySPI(&sercom1, 12, 13, 11, SPI_PAD_0_SCK_1, SERCOM_RX_PAD_3);

RF24 radio(9, 10); // CE, CSN
uint8_t buffer[32]; 
const uint8_t addresses[] = { 0xD4, 0xF6 };

Header header;
ButtonsData btns_data;
uint8_t transmissionID = 0;

bool BTN_E_Pressed = false;
bool BTN_F_Pressed = false;
uint8_t E = 0;
uint8_t F = 5;
bool TX_screen = false;

void setup() {
  pinMode(BTN_A, INPUT_PULLUP);
  pinMode(BTN_B, INPUT_PULLUP);
  pinMode(BTN_C, INPUT_PULLUP);
  pinMode(BTN_D, INPUT_PULLUP);
  pinMode(BTN_E, INPUT_PULLUP);
  pinMode(BTN_F, INPUT_PULLUP);

  LEGIT_SERIAL.begin(115200);
  // LEGIT_SERIAL.begin(9600);
  delay(2000);
  LEGIT_SERIAL.println(F("Transmitter Starting..."));

  mySPI.begin();

  pinPeripheral(11, PIO_SERCOM); // MOSI
  pinPeripheral(12, PIO_SERCOM); // MISO
  pinPeripheral(13, PIO_SERCOM); // SCK

  myWire.begin();

  pinPeripheral(4, PIO_SERCOM);
  pinPeripheral(5, PIO_SERCOM);

  LEGIT_SERIAL.println(F("BEIFORE DISPLAY INITIALIZE"));
  display.initialize();  
  display.message(F("DISPLAY TEST"));

  LEGIT_SERIAL.println("BEIFORE MPU INITIALIZE");

  mpu.initialize(myWire); // has to go first, contains I2C bypass
  LEGIT_SERIAL.println("BEIFORE COMPASS INITIALIZE");
  compass.initialize(myWire);
  LEGIT_SERIAL.println("BEIFORE BMP INITIALIZE");
  bmp.initialize(myWire);
  // initializeQMC5883L(compass);
  // initializeBMP180(bmp);

  mpu.initialize(myWire);
  compass.initialize(myWire);
  bmp.initialize(myWire);

  if (!radio.begin(&mySPI)) {
    LEGIT_SERIAL.println(F("FAILED TO INITIALIZE RADIO! CHECK HARDWARE!"));
    // display.message(F("FAILED TO INITIALIZE RADIO! CHECK HARDWARE!"));
    while (1); 
  }

  radio.setPALevel(RF24_PA_MIN);
  radio.enableDynamicPayloads();
  radio.enableAckPayload();

  radio.stopListening(); 
  radio.openWritingPipe(addresses[0]);
  radio.openReadingPipe(1, addresses[1]);


  // radio.setCRCLength(RF24_CRC_16);
  // radio.setDataRate(RF24_250KBPS);

  display.message(F("Transmitter Initialized!"));
  delay(1000);

  header.DataType = DATA_TYPE::BUTTONS_DATA_TX;
  header.RequestedData = DATA_TYPE::NONE;
  header.TransmissionID = transmissionID;

}

void loop() {
  if (WasButtonPressed(BTN_E, BTN_E_Pressed)  && !(F == 5 || F == 6)) {
    E = (E + 1) % 5;
    TX_screen = true;
  }
  if (WasButtonPressed(BTN_F, BTN_F_Pressed)) {
    F = (F + 1) % 8;
    TX_screen = false;
  }

  btns_data = ReadButtons();

  // Transmitter side
  if (TX_screen) {
    header.RequestedData = DATA_TYPE::NONE;
    switch (E) {
      case 0: {
        CompassData data = compass.readCompassFromSensor();
        display.displayMag(data, TX_screen);
        break;
      }
      case 1: {
        MPU6050Data data = mpu.readMPU6050FromSensor();
        display.displayAccel(data, TX_screen);
        break;
      }
      case 2: {
        MPU6050Data data = mpu.readMPU6050FromSensor();
        display.displayGyro(data, TX_screen);
        break;
      }
      case 3: {
        BMP180Data data = bmp.readBMP180FromSensor();
        display.displayBaro(data, TX_screen);
        break;
      }
      case 4: {
        display.displayButtons(btns_data);
        break;
      }
      default:
        break;
    }
  }
  // Receiver side
  else {
    switch (F) {
      case 0: {
        header.RequestedData = DATA_TYPE::QMC5883L_DATA_RX;
        if (header.DataType != DATA_TYPE::QMC5883L_DATA_RX) break;
        CompassData data = compass.readCompassFromBuffer(buffer);
        display.displayMag(data, TX_screen);
        break;
      }
      case 1: {
        header.RequestedData = DATA_TYPE::MPU6050_DATA_RX;
        if (header.DataType != DATA_TYPE::MPU6050_DATA_RX) break;
        MPU6050Data data = mpu.readMPU6050FromBuffer(buffer);
        display.displayAccel(data, TX_screen);
        break;
      }
      case 2: {
        header.RequestedData = DATA_TYPE::MPU6050_DATA_RX;
        if (header.DataType != DATA_TYPE::MPU6050_DATA_RX) break;
        MPU6050Data data = mpu.readMPU6050FromBuffer(buffer);
        display.displayGyro(data, TX_screen);
        break;
      }
      case 3: {
        header.RequestedData = DATA_TYPE::BMP180_DATA_RX;
        if (header.DataType != DATA_TYPE::BMP180_DATA_RX) break;
        BMP180Data data = bmp.readBMP180FromBuffer(buffer);
        display.displayBaro(data, TX_screen);
        break;
      }
      case 4: {
        header.RequestedData = DATA_TYPE::SPEEEED_DATA_RX;
        if (header.DataType != DATA_TYPE::SPEEEED_DATA_RX) break;
        SpeedData data = ReadSpeedDataFromBuffer(buffer);
        display.displaySpeed(data, TX_screen);
        break;
      }
      case 5: {
        header.RequestedData = DATA_TYPE::CALIBRATE_SPEED_RX;
        if (header.DataType != DATA_TYPE::CALIBRATE_SPEED_RX) break;
        display.message("BRESS BTN A FOR CALBIRATION, BRESS BTN C FOR RESET");
        break;
      }
      case 6: {
        header.RequestedData = DATA_TYPE::RADAR_DATA_RX;
        if (header.DataType != DATA_TYPE::RADAR_DATA_RX) {break;}
        RadarData data = ReadRadarDataFromBuffer(buffer);
        display.displayRadar(data);
        break;
      }
      case 7: {
        header.RequestedData = DATA_TYPE::CONT_RADAR_DATA_RX;
        if (header.DataType != DATA_TYPE::CONT_RADAR_DATA_RX) break;
        RadarData data = ReadRadarDataFromBuffer(buffer);
        for (int i = 0; i < 28; i+=2) {
          LEGIT_SERIAL.print(data.samples[i]);
          LEGIT_SERIAL.print(",");
          LEGIT_SERIAL.println(data.samples[i+1]);
        }
        display.message("CONT RADAR MODE");
        delay(15);
        break;
      }
      default: 
        break;
    }
  }

  // Loads buttons into buffer, alongside request for new data
  header.DataType = DATA_TYPE::BUTTONS_DATA_TX;
  header.TransmissionID = transmissionID;
  LoadHeader(buffer, header);
  LoadBufferWithButtonsData(buffer, btns_data);

  // LEGIT_SERIAL.print(F("Sending data to RX... With transmission ID:")); LEGIT_SERIAL.println(transmissionID);
  // DisplayData(buffer);
  bool success = radio.write(buffer, sizeof(buffer));

  // Saves AckPayload into buffer
  if (success) {
    transmissionID++;
    if (radio.isAckPayloadAvailable()) {
      radio.read(&buffer, sizeof(buffer));
      header = ReadHeader(buffer);
      // LEGIT_SERIAL.println(F("Success! Ack payload received: "));
      // DisplayData(buffer);
    }
    else {
      // LEGIT_SERIAL.println(F("Success, but no ACK payload returned."));
    }
  } 
  else {
    // LEGIT_SERIAL.println(F("Delivery failed (No ACK received at all)."));
  }

  // LEGIT_SERIAL.print(F("Free RAM: ")); LEGIT_SERIAL.println(freeRam());

}
