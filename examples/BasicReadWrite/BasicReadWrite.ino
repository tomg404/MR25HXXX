#include <Arduino.h>
#include <MR25HXXX.h>

#define BUF_SIZE 0x10

MR25H128 mem = MR25H128(10);
uint8_t buf[BUF_SIZE];

void print_buf(uint8_t *buf, size_t size) {
	Serial.print("[");
	for (size_t i = 0; i < size; ++i) {
		Serial.print(buf[i]);
		Serial.print(", ");
	}
	Serial.println("]");
}

void setup() {
	Serial.begin(115200);
	randomSeed(analogRead(A0));

	mem.begin();
	mem.enableWrite(); // important, don't forget!

	// mem.eraseChip();
}

void loop() {
	// read chip content into buffer and print
	if (!mem.readBytes(buf, 0, BUF_SIZE)) {
		Serial.print("Read failed!");
	}
	print_buf(buf, BUF_SIZE);

	// write random byte at random location
	buf[0] = random(0, 255);
	if (!mem.writeBytes(random(0, BUF_SIZE), buf, 1)) {
		Serial.print("Write failed!");
	}

	delay(1000);
}