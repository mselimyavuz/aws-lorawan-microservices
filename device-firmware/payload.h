#ifndef PAYLOAD_HEADER_H
#define PAYLOAD_HEADER_H

/**
*** v0.1 2024-02-16
*** v0.2 2024-02-19
*** Payload encoding for AirGuard
*** by M. Selim Yavuz
*** Encoding support 9 different values, with category 4 being a special case.
*** All numbers are fractional numbers with a single fractional precision, that can be between 
*** [-8191.9, 8191.9]. This can be expanded to [-16383.9, 16383.9] if needed w/ modification in pack().
*** The special case is an unsigned 17-bit integer that can be between [0, 131071].
*** Total payload is 27 bytes. 
*** Unpacking is done by unpacking each packed value separately.
**/

/**
*** New in v0.2:
*** - expanded the number range from [-127.9, 127.9] to [-16383.9, 16383.9]
**/

#include <stdint.h> // for uint8_t, uint16_t, uint32_t definitions
#include <math.h>

#pragma pack(push, 1)
typedef struct {
    uint8_t flag : 1;           // 1 bit for gres, special case to change the structure completely
    uint8_t extraBit : 1;       // 1 bit extra for precision for gres
    uint8_t category : 4;       // 4 bits for category (0 to 8)
    uint8_t isNegative : 1;     // 1 bit to represent the sign (0 for positive, 1 for negative)
    uint8_t integerPart : 7;    // 7 bits for the integer part (0 to 127)
    uint8_t fractionalPart : 4; // 4 bits for the fractional part (single digit)
    uint8_t extraSpace : 6;     // 6 bits to make the struct a multiple of 8, since we are using it anyway. prevents having garbage info in the payload and useful space for some sensor data
} PackedFixedPoint;
#pragma pack(pop)

typedef struct {
    float wholeNumber;
    uint32_t wholeNumberInt;
    char* category;
} UnpackedNumber;

typedef struct {
    uint8_t data[3];
} SerializedPayloadElement;

PackedFixedPoint pack(float value, uint8_t category);
UnpackedNumber unpack(PackedFixedPoint packedValue);
SerializedPayloadElement* serializePayload(PackedFixedPoint payload[]);
void deserializePayload(SerializedPayloadElement serializedPayload[], PackedFixedPoint payload[]);

#endif  // PAYLOAD_HEADER_H
