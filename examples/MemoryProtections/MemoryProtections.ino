#include <Arduino.h>
#include <MR25HXXX.h>

#define BUF_SIZE 0x30

void print_protection_mode(MR25HXXX::ProtectionMode);
void print_full_chip(MR25H128 *mem);

void setup() {
  Serial.begin(115200);
  MR25H128 mem = MR25H128(10);

  mem.begin();
  mem.enableWrite();

  /* test none protection mode */
  mem.setProtectionMode(MR25HXXX::ProtectionMode::PROT_NONE);
  print_protection_mode(mem.getProtectionMode());
  mem.eraseChip(0x1);
  print_full_chip(&mem); // everything should be 1

  /* test uq protection mode */
  mem.setProtectionMode(MR25HXXX::ProtectionMode::PROT_UQ);
  print_protection_mode(mem.getProtectionMode());
  mem.eraseChip(0x2);
  print_full_chip(&mem); // (3/4): 2, (1/4): 1

  /* test uh protection mode */
  mem.setProtectionMode(MR25HXXX::ProtectionMode::PROT_UH);
  print_protection_mode(mem.getProtectionMode());
  mem.eraseChip(0x3);
  print_full_chip(&mem); // (1/2): 3, (1/4): 2, (1/4): 1

  /* test all protection mode */
  mem.setProtectionMode(MR25HXXX::ProtectionMode::PROT_ALL);
  print_protection_mode(mem.getProtectionMode());
  mem.eraseChip(0x4);
  print_full_chip(&mem); // no 4 should appear

  /* test force erase chip */
  mem.eraseFullChip(0x5);
  print_full_chip(&mem); // everything should be 5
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

void print_full_chip(MR25H128 *mem) {
  uint8_t buf[BUF_SIZE];
  const uint16_t totalSize = mem->memorySize();

  Serial.print("Printing contents of chip with size ");
  Serial.println(totalSize);

  for (uint16_t addr = 0; addr < totalSize; addr += BUF_SIZE) {
    mem->readBytes(buf, addr, BUF_SIZE);

    for (uint16_t i = 0; i < BUF_SIZE && (addr + i) < totalSize; i++) {
      Serial.print(buf[i]);
      Serial.print(" ");
    }
    Serial.println();
  }
}