#include <Arduino.h>
#include <MR25HXXX.h>

MR25H128 mem = MR25H128(10);

void setup() {
	mem.begin();
}

void loop() {
	if (!mem.isSleeping())
		mem.sleep();
    else
        mem.wake();

    delay(1000);
}