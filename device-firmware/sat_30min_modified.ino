#include <ArduinoJson.h>
#include <ArduinoJson.hpp>
#include "payload.h"

/**
 * Copyright (C) 2021 Bosch Sensortec GmbH
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

/* If compiling this examples leads to an 'undefined reference error', refer to the README 
 * at https://github.com/BoschSensortec/Bosch-BSEC2-Library
 */
/* The new sensor needs to be conditioned before the example can work reliably. You may run this
 * example for 24hrs to let the sensor stabilize.
 */

/**
 * basic.ino sketch :
 * This is an example for illustrating the BSEC virtual outputs and
 * which has been designed to work with Adafruit ESP8266 Board
 */

#include <bsec2.h>

/* Macros used */

#define ERROR_DUR 1000

#define UART_RX_PIN 16  // GPIO2
#define UART_TX_PIN 17  // GPIO4

#define I2C_ADDRESS 0x76

#define PAYLOAD_SIZE 9

unsigned long old_time = 0;
int period = 60000; //ms

double temp = 0;
double hum = 0;
double pres = 0;
double co2 = 0;
double voc = 0;
int gres = 1;
int iaq = 0;

PackedFixedPoint iaqPacked = {0};    // Initialize all fields to 0
PackedFixedPoint tempPacked = {0};
PackedFixedPoint presPacked = {0};
PackedFixedPoint humPacked = {0};
PackedFixedPoint gresPacked = {0};
PackedFixedPoint stabPacked = {0};
PackedFixedPoint runinPacked = {0};
PackedFixedPoint co2Packed = {0};
PackedFixedPoint vocPacked = {0};

PackedFixedPoint payload[PAYLOAD_SIZE];
int lastPos = 0;

char buff[300];
int buffCount = 0;

bool sentSuccess = 0;

bool joinState = 0;

int errorCount = 0;

/* Helper functions declarations */
/**
 * @brief : This function toggles the led when a fault was detected
 */


/**
 * @brief : This function checks the BSEC status, prints the respective error code. Halts in case of error
 * @param[in] bsec  : Bsec2 class object
 */
void checkBsecStatus(Bsec2 bsec);

/**
 * @brief : This function is called by the BSEC library when a new output is available
 * @param[in] input     : BME68X sensor data before processing
 * @param[in] outputs   : Processed BSEC BSEC output data
 * @param[in] bsec      : Instance of BSEC2 calling the callback
 */
void newDataCallback(const bme68xData data, const bsecOutputs outputs, Bsec2 bsec);

/* Create an object of the class Bsec2 */
Bsec2 envSensor;

/* Entry point for the example */
void setup(void) {
  setCpuFrequencyMhz(10);
      pinMode(32, OUTPUT);
    digitalWrite(32, LOW);
        pinMode(33, OUTPUT);
    digitalWrite(33, HIGH);

    // cpu speed
    //btStop();
    /* Desired subscription list of BSEC2 outputs */
    bsecSensor sensorList[] = {
      BSEC_OUTPUT_IAQ,
      BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE,
      BSEC_OUTPUT_RAW_PRESSURE,
      BSEC_OUTPUT_RAW_HUMIDITY,
      BSEC_OUTPUT_RAW_GAS,
      BSEC_OUTPUT_STABILIZATION_STATUS,
      BSEC_OUTPUT_RUN_IN_STATUS,
      BSEC_OUTPUT_CO2_EQUIVALENT,
      BSEC_OUTPUT_BREATH_VOC_EQUIVALENT
    };

    /* Initialize the communication interfaces */
    Serial.begin(115200);
    Serial2.begin(115200, SERIAL_8N1,
                  UART_RX_PIN,
                  UART_TX_PIN);


    Wire.begin(21, 22);


    /* Valid for boards with USB-COM. Wait until the port is open */

    /* Initialize the library and interfaces */
    if (!envSensor.begin(I2C_ADDRESS, Wire)) {
      checkBsecStatus(envSensor);
    }

    /* Subsribe to the desired BSEC2 outputs */
    if (!envSensor.updateSubscription(sensorList, ARRAY_LEN(sensorList), BSEC_SAMPLE_RATE_LP)) {
      checkBsecStatus(envSensor);
    }

    /* Whenever new data is available call the newDataCallback function */
    envSensor.attachCallback(newDataCallback);

    Serial.println("BSEC library version " + String(envSensor.version.major) + "."
                  + String(envSensor.version.minor) + "."
                  + String(envSensor.version.major_bugfix) + "."
                  + String(envSensor.version.minor_bugfix));

    while(!joinState){
      delay(500); //TODO, make it non-blocking
    
    Serial2.println("AT+NJS?");
    Serial.println("*");
    }
    
  Serial.println("making sat sleep");
  digitalWrite(32, HIGH);
}

/* Function that is looped forever */
void loop(void) {
  /* Call the run function often so that the library can 
     * check if it is time to read new data from the sensor  
     * and process it.
     */

  //satReceive();

  if (!envSensor.run()) {
    checkBsecStatus(envSensor);
  }

  if (millis() - old_time > period) {
    //Serial2.println("AT+SEND=1,0,111,0,HELLO_FROM_ESP32");
    
    /* COMMENTED OUT */

    // DynamicJsonDocument JSONencoder(300);

    // JSONencoder["t"] = round2(temp);
    // JSONencoder["h"] = round2(hum);
    // JSONencoder["pres"] = round2(pres);
    // JSONencoder["i"] = iaq;
    // JSONencoder["c"] = round2(co2);
    // JSONencoder["v"] = round2(voc);
    // JSONencoder["g"] = int(gres/1000);

    digitalWrite(32, LOW);
    while (!sentSuccess) {
      if(errorCount==50){
        Serial2.println("ATZ");
        errorCount = 0;
        Serial.println("resetted satellite");
      }
      delay(1000); //TODO make it non-blocking
      Serial.println("trying to send");
      Serial2.print("AT+SEND=1,0,111,0,");
      
      // Serial2.print("temp:");
      // Serial2.print(temp);
      // Serial2.print("_hum:");
      // Serial2.print(hum);
      // Serial2.print("_pressure:");
      // Serial2.println(pres);

      // serializeJson(JSONencoder, Serial2); 

      SerializedPayloadElement* serializedPayload = serializePayload(*payload); // This is binary now, we can send it
      Serial2.print(serializedPayload); // send it to sat
      lastPos = 0; // reset array position, since it's a new payload

      Serial2.println();
      satReceive();
      errorCount++;
    }

    Serial.println("transmission succesfull");
    errorCount = 0;
    digitalWrite(32, HIGH);
    sentSuccess = 0;
    old_time = millis();
  }
}

void satReceive() {
  while (Serial2.available() > 0) {
    char a = Serial2.read();
    //Serial.write(a);
    if (a == 3 || a == '\n' || a == '\0') {
      buffCount = 0;
      printArray();
      if (strstr(buff, "ERROR")) {
        Serial.println("error detected");
        sentSuccess = 0;
      } else if (strstr(buff, "QUEUE")) {
        Serial.println("Successfull queue");
        sentSuccess = 1;
      } else if (strstr(buff, "NJS:1")){
        joinState = 1;
      }
      clear();
    } else {
      buff[buffCount] = a;
      buffCount++;
    }
    //String received =Serial2.readStringUntil(3);
    //Serial.print(received);
  }
}


void newDataCallback(const bme68xData data, const bsecOutputs outputs, Bsec2 bsec) {
  if (!outputs.nOutputs) {
    return;
  }

  Serial.println("BSEC outputs:\n\ttimestamp = " + String((int)(outputs.output[0].time_stamp / INT64_C(1000000))));
  for (uint8_t i = 0; i < outputs.nOutputs; i++) {
    const bsecData output = outputs.output[i];
    switch (output.sensor_id) {
      case BSEC_OUTPUT_IAQ:
        Serial.println("\tiaq = " + String(output.signal));
        Serial.println("\tiaq accuracy = " + String((int)output.accuracy));
        iaq = (int)output.signal;
        
        iaqPacked = payload.pack((float)iaq, 0x0);
        
        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = iaqPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = iaqPacked;
          lastPos++;
        }
        
        break;
      case BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE:
        Serial.println("\ttemperature = " + String(output.signal));
        temp = output.signal;
        tempPacked = payload.pack((float)temp, 0x1);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = tempPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = tempPacked;
          lastPos++;
        }

        break;
      case BSEC_OUTPUT_RAW_PRESSURE:
        Serial.println("\tpressure = " + String(output.signal));
        pres = output.signal;
        presPacked = payload.pack((float)pres, 0x2);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = presPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = presPacked;
          lastPos++;
        }
        
        break;
      case BSEC_OUTPUT_RAW_HUMIDITY:
        Serial.println("\thumidity = " + String(output.signal));
        hum = output.signal;
        humPacked = payload.pack((float)hum, 0x3);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = humPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = humPacked;
          lastPos++;
        }
        
        break;
      case BSEC_OUTPUT_RAW_GAS:
        Serial.println("\tgas resistance = " + String(output.signal));
        gres = output.signal;
        gresPacked = payload.pack((float)gres, 0x4);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = gresPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = gresPacked;
          lastPos++;
        }
        
        break;
      case BSEC_OUTPUT_STABILIZATION_STATUS:
        Serial.println("\tstabilization status = " + String(output.signal));
        stab = output.signal;
        stabPacked = payload.pack((float)stab, 0x5);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = stabPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = stabPacked;
          lastPos++;
        }
        
        break;
      case BSEC_OUTPUT_RUN_IN_STATUS:
        Serial.println("\trun in status = " + String(output.signal));
        runin = output.signal;
        runinPacked = payload.pack((float)runin, 0x6);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = runinPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = runinPacked;
          lastPos++;
        }
        
        break;
      case BSEC_OUTPUT_CO2_EQUIVALENT:
        co2 = output.signal;
        co2Packed = payload.pack((float)co2, 0x7);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = co2Packed;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = co2Packed;
          lastPos++;
        }
        
        break;
      case BSEC_OUTPUT_BREATH_VOC_EQUIVALENT:
        voc = output.signal;
        vocPacked = payload.pack((float)voc, 0x8);

        if (lastPos < PAYLOAD_SIZE) {
          payload[lastPos] = vocPacked;
          lastPos++;
        }
        else {
          lastPos = 0;
          payload[lastPos] = vocPacked;
          lastPos++;
        }
        
        break;
      default:
        break;
    }
  }
}

void checkBsecStatus(Bsec2 bsec) {
  if (bsec.status < BSEC_OK) {
    Serial.println("BSEC error code : " + String(bsec.status));

  } else if (bsec.status > BSEC_OK) {
    Serial.println("BSEC warning code : " + String(bsec.status));
  }

  if (bsec.sensor.status < BME68X_OK) {
    Serial.println("BME68X error code : " + String(bsec.sensor.status));

  } else if (bsec.sensor.status > BME68X_OK) {
    Serial.println("BME68X warning code : " + String(bsec.sensor.status));
  }
}

double round2(double value) {
  return (int)(value * 100 + 0.5) / 100.0;
}

void clear() {
  for (int i = 0; i < 300; i++) {
    buff[i] = 0;
  }
}
void printArray() {
  for (int i = 0; i < 300; i++) {
    if (buff[i] == 0) break;
    Serial.print(buff[i]);
  }
  Serial.println();
}