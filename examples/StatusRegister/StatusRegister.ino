#include <Arduino.h>
#include <MR25HXXX.h>

MR25H128 mem = MR25H128(10);

void print_protection_mode(MR25HXXX::ProtectionMode);

void setup() {
  Serial.begin(115200);
  mem.begin();

  // get current status register from chip
  MR25HXXX::StatusRegister old_sr = mem.readStatusRegister();

  // make new (clean) status register and write to chip
  MR25HXXX::StatusRegister sr;
  sr.raw = 0;
  mem.writeStatusRegister(sr);

  // read out status register
  sr = mem.readStatusRegister();
  Serial.print("Raw status register (in decimal): ");
  Serial.print(sr.raw);
  Serial.println(" (should be 0)");
  Serial.println();

  // set unused status register bits that can't be set otherwise
  sr.raw |= (1 << 6);
  sr.raw |= (1 << 5);
  sr.raw |= (1 << 4);
  sr.raw |= (1 << 0);
  mem.writeStatusRegister(sr);
  sr = mem.readStatusRegister();
  Serial.print("Raw status register (in decimal): ");
  Serial.print(sr.raw);
  Serial.println(" (should be 113)\n");

  // manually set WEL bit
  sr.raw |= (1 << 1);
  mem.writeStatusRegister(sr);
  sr = mem.readStatusRegister();
  Serial.print("Raw status register (in decimal): ");
  Serial.print(sr.raw);
  Serial.println(" (should be 115)");
  Serial.print("Is WREN set: ");
  Serial.print(mem.isWriteEnabled());
  Serial.println(" (should be 1)");

  // Restore original status register
  mem.writeStatusRegister(old_sr);
}

void loop() {}

void print_protection_mode(MR25HXXX::ProtectionMode p) {
  Serial.print("Protection mode: ");
  switch (p) {
  case MR25HXXX::ProtectionMode::PROT_NONE:
    Serial.print("PROT_NONE");
    break;
  case MR25HXXX::ProtectionMode::PROT_UQ:
    Serial.print("PROT_UQ (upper quarter)");
    break;
  case MR25HXXX::ProtectionMode::PROT_UH:
    Serial.print("PROT_UH (upper half)");
    break;
  case MR25HXXX::ProtectionMode::PROT_ALL:
    Serial.print("PROT_ALL");
    break;
  case MR25HXXX::ProtectionMode::PROT_UNKNOWN:
    Serial.print("PROT_UNKNOWN");
    break;
  }
  Serial.print("\n");
}