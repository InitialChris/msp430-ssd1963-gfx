#include <Arduino.h>
#include "SSD1963_16bit.h"
#include <USBSerial.h>

SSD1963_16bit tft;

// USB CDC: shows up as a virtual serial port on the PC (no real baud rate).
USBSerial mySerial(1);

// USBSerial calls usbDebugLog() from HAL_UCS.c: no-op here, just for the linker.
extern "C" void usbDebugLog(const char *msg, uint16_t val) {
    (void)msg;
    (void)val;
}

#define BUILT_IN_LED   P1_4

// Frame protocol constants
#define SYNC_0          0xAA
#define SYNC_1          0x55

#define CMD_FRAME_BEGIN 0x01
#define CMD_FRAME_END   0x02
#define CMD_WRITE_RECT  0x03
#define CMD_SET_MODE    0x04
#define CMD_GET_INFO    0x05

#define RESP_ACK        0x06
#define RESP_NACK       0x15

// Static buffer: 480 * 2 pixels = 960 uint16_t = 1920 bytes of SRAM
#define MAX_CHUNK_PIXELS 960
static uint16_t pixelBuf[MAX_CHUNK_PIXELS];

// 0 = draw on the visible page, so the transfer shows up while it runs;
// 1 = draw on the hidden page and flip it in at FRAME_END.
static bool doubleBuffer = true;
static uint8_t framePage = 0;

static void beginFrame(void) {
    if (doubleBuffer) {
        framePage = (uint8_t)((tft.getShownPage() + 1) % tft.availablePages());
    } else {
        framePage = tft.getShownPage();
    }
    tft.setPage(framePage);
}

#pragma pack(push, 1)
struct RectHeader {
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
};
#pragma pack(pop)

// CRC16 identical to the bit-per-bit version (poly 0x1021, MSB-first), but
// table driven: two lookups per byte instead of eight iterations.
static uint16_t crcTable[256];

static void crc16_init(void) {
    for (uint16_t i = 0; i < 256; i++) {
        uint16_t c = (uint16_t)(i << 8);
        for (uint8_t b = 0; b < 8; b++) {
            c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
        }
        crcTable[i] = c;
    }
}

static inline uint16_t crc16_update(uint16_t crc, uint8_t data) {
    return (uint16_t)((crc << 8) ^ crcTable[((crc >> 8) ^ data) & 0xFF]);
}

// Bulk read: USBSerial::available() returns 0/1 only, so read(buffer, size)
// drains the USB FIFO in one call.
static bool readBytesExact(uint8_t *dst, size_t len, uint32_t timeoutMs = 500) {
    size_t count = 0;
    uint32_t start = millis();
    while (count < len) {
        int n = mySerial.read(dst + count, len - count);
        if (n > 0) {
            count += (size_t)n;
            start = millis();
        } else if (millis() - start > timeoutMs) {
            return false;
        }
    }
    return true;
}

void setup() {
    pinMode(BUILT_IN_LED, OUTPUT);
    digitalWrite(BUILT_IN_LED, HIGH);

    crc16_init();
    mySerial.begin();

    if (!tft.begin()) {
        while (1);
    }
    tft.setRotation(SSD1963_Rotation::DEG_180);
    tft.fillScreen(0x0000);
    tft.setBacklight(255);

    // Boot splash message
    tft.setTextColor(0x07E0); // Green
    tft.setTextSize(2);
    tft.setCursor(20, 20);
    tft.println("SSD1963 Serial Streamer Ready");
    tft.setTextColor(0xFFFF);
    tft.setTextSize(1);
    tft.setCursor(20, 50);
    tft.println("Waiting for RGB565 chunks over USB CDC...");
}

void loop() {
    uint8_t head[3];
    if (!readBytesExact(head, sizeof(head))) return;

    if (head[0] != SYNC_0 || head[1] != SYNC_1) return;

    uint8_t cmd = head[2];

    if (cmd == CMD_FRAME_BEGIN) {
        beginFrame();
        mySerial.write(RESP_ACK);
        return;
    }

    if (cmd == CMD_FRAME_END) {
        if (doubleBuffer) {
            tft.showPage(framePage);
        }
        mySerial.write(RESP_ACK);
        return;
    }

    if (cmd == CMD_SET_MODE) {
        uint8_t mode;
        if (!readBytesExact(&mode, sizeof(mode))) {
            mySerial.write(RESP_NACK);
            return;
        }
        doubleBuffer = (mode != 0);
        mySerial.write(RESP_ACK);
        return;
    }

    if (cmd == CMD_GET_INFO) {
        // width, height, max chunk pixels (all u16 LE), then the page count.
        const uint16_t w = (uint16_t)tft.width();
        const uint16_t h = (uint16_t)tft.height();
        uint8_t reply[7];
        reply[0] = (uint8_t)(w & 0xFF);
        reply[1] = (uint8_t)(w >> 8);
        reply[2] = (uint8_t)(h & 0xFF);
        reply[3] = (uint8_t)(h >> 8);
        reply[4] = (uint8_t)(MAX_CHUNK_PIXELS & 0xFF);
        reply[5] = (uint8_t)(MAX_CHUNK_PIXELS >> 8);
        reply[6] = tft.availablePages();
        mySerial.write(reply, sizeof(reply));
        return;
    }

    if (cmd == CMD_WRITE_RECT) {
        RectHeader hdr;
        if (!readBytesExact((uint8_t *)&hdr, sizeof(hdr))) {
            mySerial.write(RESP_NACK);
            return;
        }

        uint32_t numPixels = (uint32_t)hdr.w * (uint32_t)hdr.h;
        if (numPixels == 0 || numPixels > MAX_CHUNK_PIXELS) {
            mySerial.write(RESP_NACK);
            return;
        }

        size_t payloadBytes = numPixels * 2;
        if (!readBytesExact((uint8_t *)pixelBuf, payloadBytes)) {
            mySerial.write(RESP_NACK);
            return;
        }

        uint8_t crcBytes[2];
        if (!readBytesExact(crcBytes, 2)) {
            mySerial.write(RESP_NACK);
            return;
        }
        uint16_t recvCrc = (uint16_t)crcBytes[0] | ((uint16_t)crcBytes[1] << 8);

        // CRC over cmd + header + payload
        uint16_t calcCrc = 0xFFFF;
        calcCrc = crc16_update(calcCrc, cmd);
        const uint8_t *hdrPtr = (const uint8_t *)&hdr;
        for (size_t i = 0; i < sizeof(hdr); i++) calcCrc = crc16_update(calcCrc, hdrPtr[i]);
        const uint8_t *pixPtr = (const uint8_t *)pixelBuf;
        for (size_t i = 0; i < payloadBytes; i++) calcCrc = crc16_update(calcCrc, pixPtr[i]);

        if (calcCrc != recvCrc) {
            mySerial.write(RESP_NACK);
            return;
        }

        tft.drawFastRGBBitmap((int16_t)hdr.x, (int16_t)hdr.y, pixelBuf, (int16_t)hdr.w, (int16_t)hdr.h);
        mySerial.write(RESP_ACK);
    }
}
