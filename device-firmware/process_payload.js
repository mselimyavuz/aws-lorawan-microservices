const fs = require('fs');

function categoryName(categoryNum) {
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

// Function to deserialize and unpack the payload
function deserializeAndUnpack(serializedPayload) {
    const payloadSize = serializedPayload.length;
    const payload = [];

    for (let i = 0; i < payloadSize; ++i) {
        const packedData = serializedPayload[i];
        // 0x80     x lowest bit of integer part
        // 0x40     x isNegative
        // 0x3C     xxxx category
        // 0x02     x extra bit
        // 0x01     x flag
        // 1xC0     xx lower fractional part
        // 1x3F     xx xxxx high 6 bits of integer part
        // 2xFC     xxxx xx extra space
        // 2x03     xx higher fractional part
        const packedValue = {
            flag: (packedData[0] & 0x01),                    // Flag indicating special case for GRES
            extraBit: (packedData[0] & 0x02) >> 1,       // Get the highest bit as extraBit
            category: (packedData[0] & 0x3C) >> 2,        // Get the next 4 bits for category
            isNegative: (packedData[0] & 0x40) >> 6,      // Get the highest bit for isNegative
            integerPart: (packedData[1] & 0x3F) << 1 | ((packedData[0] & 0x80) >> 7), // Combine bits for integerPart
            fractionalPart: ((packedData[1] & 0xC0) >> 6) | ((packedData[2] & 0x03) << 2), 
            extraSpace: (packedData[2] & 0xFC) >> 2         // Get the extraSpace
        };
        // console.log(`Element ${i + 1}: [${packedData.map(num => num.toString(2).padStart(8, '0')).join(', ')}]`);
        // console.log(`flag: ${packedValue.flag.toString(2)}\nextraBit: ${packedValue.extraBit.toString(2)}\ncategory: ${packedValue.category.toString(2)}`);
        // console.log(`isNegative: ${packedValue.isNegative.toString(2)}\nintegerPart: ${packedValue.integerPart.toString(2)}\nfractionalPart: ${packedValue.fractionalPart.toString(2)}\n`);

        let unpackedValue;
        let category;
        if (packedValue.flag === 1) {
            // Special case: GRES
            unpackedValue = (
                ((packedValue.extraBit << 16)) |
                (packedValue.category << 12) |
                (packedValue.isNegative << 11) |
                (packedValue.integerPart << 4) |
                packedValue.fractionalPart
            );
            // let val = 53000;
            // console.log(`value: ${val.toString(2)}\npackedvalue.extraBit: ${packedValue.extraBit.toString(2)}\npackedValue.category: ${packedValue.category.toString(2)}\npackedValue.isNegative: ${packedValue.isNegative.toString(2)}\npackedValue.integerPart: ${packedValue.integerPart.toString(2)}\npackedValue.fractionalPart: ${packedValue.fractionalPart.toString(2)}\n`);
            category = categoryName(4);
        } else {
            // General case
            const sign = packedValue.isNegative ? -1 : 1;
            unpackedInt = (packedValue.extraSpace << 7) | packedValue.integerPart;
            unpackedValue = sign * (unpackedInt + (packedValue.fractionalPart / 10));
            category = categoryName(packedValue.category);
        }

        payload.push({
            category,
            value: unpackedValue
        });
    }

    return payload;
}

// Test data
const binaryData = [
    [0b10000000, 0b01000000, 0b00000000],
    [0b00000100, 0b01111010, 0b00001101],
    [0b01001000, 0b01101111, 0b00000100],
    [0b11001100, 0b00001111, 0b00000000],
    [0b01110001, 0b00111000, 0b00000010],
    [0b10010100, 0b00111111, 0b00000000],
    [0b00011000, 0b00111111, 0b00000000],
    [0b10011100, 0b10010101, 0b01101101],
    [0b00100000, 0b10000111, 0b00000001]
  ];
 

/* 
Expected output:
Index: 0, Unpacked Value: 1.1, Category Name: IAQ
Index: 1, Unpacked Value: 500.5, Category Name: TEMP
Index: 2, Unpacked Value: -222.1, Category Name: PRES
Index: 3, Unpacked Value: -31.0, Category Name: HUM
Index: 4, Unpacked Value: 53000, Category Name: GRES
Index: 5, Unpacked Value: 127.0, Category Name: STATUS_STABILIZATION
Index: 6, Unpacked Value: 126.0, Category Name: RUN_IN_STATUS
Index: 7, Unpacked Value: 3499.6, Category Name: CO2
Index: 8, Unpacked Value: 14.6, Category Name: VOC
*/

const unpackedPayload = deserializeAndUnpack(binaryData);

// Output the results
for (let i = 0; i < unpackedPayload.length; ++i) {
    const element = unpackedPayload[i];
    console.log(`Index: ${i}, Unpacked Value: ${element.value}, Category Name: ${element.category}`);

}

const jsonOutput = {};

for (let i = 0; i < unpackedPayload.length; ++i) {
    const element = unpackedPayload[i];
    jsonOutput[element.category] = element.value;
}

const jsonString = JSON.stringify(jsonOutput, null, 2);

console.log(jsonString);

const filePath = 'output.json';

fs.writeFileSync(filePath, jsonString);

console.log(`JSON data has been saved to ${filePath}`);