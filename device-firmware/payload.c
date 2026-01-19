/**
*** 2024-02-16
*** Payload encoding for Kozalak
*** by M. Selim Yavuz
*** Encoding support 9 different values, with category 4 being a special case.
*** All numbers are fractional numbers with a single fractional precision, that can be between [-127, 127].
*** The special case is an unsigned 17-bit integer that can be between [0, 131071].
*** Total payload is 27 bytes. 
*** Unpacking is done by unpacking each packed value separately.
*/

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "payload.h"

#define PAYLOAD_SIZE 9


char* categoryName(int categoryNum) {
    switch (categoryNum) {
        case 0: return "IAQ";
        case 1: return "TEMP"; 
        case 2: return "PRES"; 
        case 3: return "HUM"; 
        case 4: return "GRES";
        case 5: return "STATUS_STABILIZATION";
        case 6: return "RUN_IN_STATUS";
        case 7: return "CO2"; 
        case 8: return "VOC"; 
        default: return "No such category";
    }
}

// Function to pack numbers
PackedFixedPoint pack(float value, uint8_t category) {
    PackedFixedPoint result;

    // Map the category to the appropriate bits (4 bits for 9 categories)
    // 0000 (0) -> iaq      BSEC_OUTPUT_IAQ
    // 0001 (1) -> temp     BSEC_OUTPUT_SENSOR_HEAT_COMPENSATED_TEMPERATURE
    // 0010 (2) -> pres     BSEC_OUTPUT_RAW_PRESSURE
    // 0011 (3) -> hum      BSEC_OUTPUT_RAW_HUMIDITY
    // 0100 (4) -> gres     BSEC_OUTPUT_RAW_GAS ------------- Needs to be able be 5 digits, i.e. 17 bits
    // 0101 (5) ->          BSEC_OUTPUT_STABILIZATION_STATUS
    // 0110 (6) ->          BSEC_OUTPUT_RUN_IN_STATUS
    // 0111 (7) -> co2      BSEC_OUTPUT_CO2_EQUIVALENT
    // 1000 (8) -> voc      BSEC_OUTPUT_BREATH_VOC_EQUIVALENT
    // It should be between [0, 8]
    uint8_t categoryBits = (uint8_t)fmax(0, fmin(8, category));

    // Determine the type of the value
    if (categoryBits == 0b0100) {
        uint32_t intValue = (uint32_t)value;
        result.flag = 1;
        // 0001 0000 0000 0000 0000
        result.extraBit = (intValue & 0x10000) >> 16; // Get the highest bit, for extraBit
        // 0000 1111 0000 0000 0000
        result.category = (intValue & 0x0F000) >> 12; // Get the next 4 bits, for category
        // 0000 0000 1000 0000 0000
        result.isNegative = (intValue & 0x00800) >> 11; // Get the next 1 bit, for isNegative
        // 0000 0000 0111 1111 0000
        result.integerPart = (intValue & 0x007F0) >> 4; // Get the next 7 bits, for integerPart
        // 0000 0000 0000 0000 1111
        result.fractionalPart = (intValue & 0x0000F); // Get the lowest 4 bits, for fractionalPart, total 17 bits for values [0, 131071]
        // printf("\nuint32 value: %b\n", intValue);
        result.extraSpace = 0; // We can use this if we need a larger number than 131k
    }
    else {
        // Determine if the value is negative
        uint8_t isNegative = (value < 0) ? 1 : 0;
        if (isNegative == 1) { // To get the integer part correctly, remove the sign if there is one
            value *= -1;
        }

        // Ensure the integer part is within [0, 127] (7 bits)
        // If larger than 127, assign 127. If smaller than 0, assign 0
        uint8_t integerPart = (uint8_t)fmax(0, fmin(127, value));
        
        uint16_t integerBig = (uint16_t)fmax(0, fmin(16383, value)); // need this for numbers larger than 127
        uint32_t integerNoControl = (uint32_t)value; // get the fraction correctly for numbers larger than 16k

        // Ensure the fractional part is a single digit
        uint8_t fractionalPart = (uint8_t)floor((value - integerNoControl) * 10);

        // printf("value: %.5f, integerPart: %d, integerNoControl: %d, fractionalPart: %d, isNegative: %d\n", value, integerPart, integerNoControl, fractionalPart, isNegative);

        result.flag = 0;
        result.extraBit = 0;
        result.category = categoryBits;
        result.isNegative = isNegative;
        result.fractionalPart = fractionalPart;

        if (integerNoControl <= 127) {
            result.integerPart = integerPart;
            result.extraSpace = 0;
        }
        else {
            uint8_t loNumber = integerBig & 0x7F; // get the least significant 7 bits
            uint8_t hiNumber = (integerBig & 0x1F80) >> 7; // get the high 6 bits, should not be higher than this
            // printf("\nactual number: %b %u\n", integerBig, integerBig);
            // printf("high number: %b\n", hiNumber);
            // printf("low number: %b\n", loNumber);
            result.integerPart = loNumber;
            result.extraSpace = hiNumber;
        }
    }
    
    return result;
}

// Function to unpack numbers
UnpackedNumber unpack(PackedFixedPoint packedValue) {
    UnpackedNumber result;

    if (packedValue.flag == 0) {
        float integerPart = packedValue.integerPart;
        float wholeNumber;
        if (packedValue.extraSpace != 0) {
            wholeNumber = ((packedValue.extraSpace << 7) | packedValue.integerPart) + ((float)packedValue.fractionalPart / 10.0);
            // printf("\nreceived number: %b %b\n", packedValue.extraSpace, packedValue.integerPart);
        }
        else {
            wholeNumber = integerPart + ((float)packedValue.fractionalPart / 10.0);
        }
        
        wholeNumber *= packedValue.isNegative ? -1 : 1; // Adjust for negative values

        result.wholeNumber = wholeNumber;
        result.category = categoryName(packedValue.category);
    }
    else {
        result.category = "GRES"; // We assign manually, because packedValue.category is part of the number
        // We OR everything in their correct locations to get the actual number
        // printf("Correct Number: %04B\n", 98000);
        // printf("extraBit: %04B\n", packedValue.extraBit);
        // printf("category: %04B\n", packedValue.category);
        // printf("isNegative: %04B\n", packedValue.isNegative);
        // printf("integerPart: %04B\n", packedValue.integerPart);
        // printf("fractionalPart: %04B\n", packedValue.fractionalPart);

        result.wholeNumberInt = (uint32_t)(
            (packedValue.extraBit << 16) |
            (packedValue.category << 12) |
            (packedValue.isNegative << 11) |
            (packedValue.integerPart << 4) |
            packedValue.fractionalPart
        );

        // printf("wholeNumberInt: %04B\n", result.wholeNumberInt);
    }

    return result;
}

// Function to pack the payload elements
SerializedPayloadElement* serializePayload(PackedFixedPoint payload[PAYLOAD_SIZE]) {
    SerializedPayloadElement* serializedPayload = malloc(PAYLOAD_SIZE * sizeof(SerializedPayloadElement));

    for (int i = 0; i < PAYLOAD_SIZE; ++i) {
        // Assuming each payload element is 3 bytes
        memcpy(serializedPayload[i].data, &payload[i], sizeof(uint8_t) * 3);
    }

    return serializedPayload;
}

// Function to unpack the payload elements
void deserializePayload(SerializedPayloadElement* serializedPayload, PackedFixedPoint payload[PAYLOAD_SIZE]) {
    for (int i = 0; i < PAYLOAD_SIZE; ++i) {
        // Assuming each payload element is 3 bytes
        memcpy(&payload[i], serializedPayload[i].data, sizeof(uint8_t) * 3);
    }
}

int main() {
    srand(time(NULL));
    
    // Create an array of 9 payload elements
    PackedFixedPoint payload[PAYLOAD_SIZE];

    // Populate the array with sample data
    // for (int i = 0; i < PAYLOAD_SIZE; ++i) {
    //     uint8_t category = rand() % 9;
    //     float originalValue = -23.3 + (rand() % 100); 
    //     if (category == 4) {
    //         originalValue = 130000;
    //     }
    //     payload[i] = pack(originalValue, category);
    // }
    payload[0] = pack(1.1, 0);
    payload[1] = pack(500.5, 1);
    payload[2] = pack(-222.1, 2);
    payload[3] = pack(-31.0, 3);
    payload[4] = pack(53000, 4);
    payload[5] = pack(127.0, 5);
    payload[6] = pack(126.0, 6);
    payload[7] = pack(3499.6, 7);
    payload[8] = pack(14.7, 8);
    
    
    // Serialize the payload
    printf("Serializing payload...\n");
    SerializedPayloadElement* serializedPayload = serializePayload(payload);
    for (size_t i = 0; i < PAYLOAD_SIZE; ++i) {
        printf("Element %zu: ", i);
        for (size_t j = 0; j < sizeof(serializedPayload[i].data); ++j) {
            printf("%08B ", serializedPayload[i].data[j]); 
        }
        printf("\n");
    }    
    printf("Done. Total Payload Size: %zu bytes\n", sizeof(*serializedPayload) * PAYLOAD_SIZE);
    
    // Deserialize the payload back to PackedFixedPoint array
    PackedFixedPoint deserializedPayload[PAYLOAD_SIZE];
    deserializePayload(serializedPayload, deserializedPayload);

    // Access and use the elements of the array as needed
    for (int i = 0; i < PAYLOAD_SIZE; ++i) {
        UnpackedNumber element = unpack(deserializedPayload[i]);
        if (strcmp(element.category, "GRES") == 0) {
            printf("Index: %d, Unpacked Value: %u, Category Name: %s\n", i, element.wholeNumberInt, element.category);
        }
        else {
            printf("Index: %d, Unpacked Value: %.1f, Category Name: %s\n", i, element.wholeNumber, element.category);
        }
    }
    
    // Free the memory allocated for the serialized payload
    free(serializedPayload);

    return 0;
}
