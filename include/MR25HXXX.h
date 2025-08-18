/**
 * Copyright 2025 Tom Gaimann
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 * this list of conditions and the following disclaimer in the documentation
 * and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS”
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
#include <Arduino.h>
#include <SPI.h>

namespace MR25HXXX {

namespace constants {
constexpr uint32_t SPI_CLOCK_RATE = 40000;
constexpr size_t READ_BUFFER_SIZE = 8;
constexpr uint8_t INSTRUCTION_WREN = 0x06;
constexpr uint8_t INSTRUCTION_WRDI = 0x04;
constexpr uint8_t INSTRUCTION_RDSR = 0x05;
constexpr uint8_t INSTRUCTION_WRSR = 0x01;
constexpr uint8_t INSTRUCTION_READ = 0x03;
constexpr uint8_t INSTRUCTION_WRITE = 0x02;
constexpr uint8_t INSTRUCTION_SLEEP = 0xB9;
constexpr uint8_t INSTRUCTION_WAKE = 0xAB;
}; // namespace constants

namespace td {
struct uint16_tag {};
struct uint32_tag {};
template <typename T> struct type_tag {};
template <> struct type_tag<uint16_t> {
	using type = uint16_tag;
};
template <> struct type_tag<uint32_t> {
	using type = uint32_tag;
};
} // namespace td

union StatusRegister {
	uint8_t raw;
	struct {
		uint8_t : 1;
		uint8_t WEL : 1;
		uint8_t BP0 : 1;
		uint8_t BP1 : 1;
		uint8_t : 3;
		uint8_t SRWD : 1;
	};
};

enum class ProtectionMode : uint8_t {
	PROT_NONE = 0,
	PROT_UQ = 1,
	PROT_UH = 2,
	PROT_ALL = 3,
	PROT_UNKNOWN // should only be set when begin() was not yet called
};

template <typename addr_t, addr_t MEMORY_SIZE> class MR25HXXX {
  private:
	uint8_t _csPin;
	SPISettings _spiSettings;
	ProtectionMode _protectionMode;
	bool _isStatusRegisterWritable; // true if SWRD bit is 0
	bool _isWriteEnabled; // WEL bit; always reset to 0 on power cycling
	bool _isSleeping;

	/**
	 * Select the memory chip by setting CS low (active low).
	 */
	inline void _select() { digitalWrite(_csPin, LOW); }

	/**
	 * Deselect the memory chip.
	 */
	inline void _deselect() { digitalWrite(_csPin, HIGH); }

	/**
	 * Wrapper function to begin SPI transaction and select memory chip.
	 */
	inline void _beginTransaction() {
		SPI.beginTransaction(_spiSettings);
		_select();
	}

	/**
	 * Wrapper function to end SPI transaction and deselect memory chip.
	 */
	inline void _endTransaction() {
		_deselect();
		SPI.endTransaction();
	}

	/**
	 * Helper function that just sends the address via SPI. Specialized versions
	 * (via tag dispatching) for uint16_t and uint32_t below.
	 */
	static inline void _sendAddress(addr_t address) {
		_sendAddressImpl(address, typename td::type_tag<addr_t>::type{});
	}
	static inline void _sendAddressImpl(uint16_t address, td::uint16_tag) {
		SPI.transfer16(address);
	};
	static inline void _sendAddressImpl(uint32_t address, td::uint32_tag) {
		SPI.transfer16((uint16_t)(address >> 8));
		SPI.transfer((uint8_t)(address & 0xFF));
	};

  public:
	/**
	 * Default constructor.
	 */
	MR25HXXX(uint8_t csPin)
	    : _csPin{csPin}, _spiSettings{SPISettings(constants::SPI_CLOCK_RATE,
	                                              MSBFIRST, SPI_MODE0)},
	      _protectionMode{ProtectionMode::PROT_UNKNOWN},
	      _isStatusRegisterWritable{/* actually unknown before begin */ false},
	      _isWriteEnabled{false}, _isSleeping{false} {};

	/**
	 * Returns the total memory size.
	 */
	static constexpr addr_t memorySize() { return MEMORY_SIZE; }

	/**
	 * Initialize memory chip.
	 */
	void begin() {
		pinMode(_csPin, OUTPUT);
		digitalWrite(_csPin, HIGH); // Set CS high initially
		SPI.begin();

		// parse status register
		StatusRegister sr{readStatusRegister()};
		_protectionMode = getProtectionMode(sr);
		_isStatusRegisterWritable = isStatusRegisterWritable(sr);
	}

	/**
	 * Uninitialize memory chip.
	 */
	void end() {
		if (_isSleeping)
			wake();
		if (_isWriteEnabled)
			disableWrite();
		SPI.end();
	}

	/**
	 * Read and return the memories status register.
	 */
	StatusRegister readStatusRegister() {
		StatusRegister sr{};

		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_RDSR);
		sr.raw = SPI.transfer(0x00); // Dummy byte to read data
		_endTransaction();

		return sr;
	}

	/**
	 * Write the memory chips status register directly. Warning: Only use this
	 * function if you know what you are doing.
	 */
	void writeStatusRegister(StatusRegister sr) {
		// temporarily set required status bits to write the status register
		if (!_isWriteEnabled)
			enableWrite();
		if (!_isStatusRegisterWritable)
			enableWriteStatusRegister();

		// update class internal members
		_protectionMode = getProtectionMode(sr);
		_isWriteEnabled = (sr.WEL == 1);
		_isStatusRegisterWritable = (sr.SRWD == 0);

		// write status register to chip
		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WRSR);
		SPI.transfer(sr.raw);
		_endTransaction();

		if (!_isStatusRegisterWritable)
			disableWriteStatusRegister();
		if (!_isWriteEnabled)
			disableWrite();
	}

	/**
	 * Clears the SRWD (status register write disable) bit.
	 */
	void enableWriteStatusRegister() {
		bool oldWelState{_isWriteEnabled};

		if (_isStatusRegisterWritable) // return if already set to zero
			return;
		if (!_isWriteEnabled) // necessary to clear SRWD bit
			enableWrite();

		// get old status register state and clear SRWD bit
		StatusRegister sr{readStatusRegister()};
		sr.SRWD = 0;
		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WRSR);
		SPI.transfer(sr.raw);
		_endTransaction();

		// restore old WEL state if necessary
		if (!oldWelState)
			disableWrite();

		_isStatusRegisterWritable = true;
	}

	/**
	 * Sets the SRWD (status register write disable) bit.
	 */
	void disableWriteStatusRegister() {
		bool oldWelState{_isWriteEnabled};

		if (_isStatusRegisterWritable) // return if already set to zero
			return;
		if (!_isWriteEnabled) // necessary to clear SRWD bit
			enableWrite();

		// get old status register state and clear SRWD bit
		StatusRegister sr{readStatusRegister()};
		sr.SRWD = 1;
		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WRSR);
		SPI.transfer(sr.raw);
		_endTransaction();

		// restore old WEL state if necessary
		if (!oldWelState)
			disableWrite();

		_isStatusRegisterWritable = false;
	}

	/**
	 * Return true if SRWD (status register write disable) bit is not set.
	 */
	static bool isStatusRegisterWritable(StatusRegister sr) {
		return sr.SRWD == 0;
	}

	/**
	 * Reads status register from chip and returns true if SRWD (status register
	 * write disable) bit is not set.
	 */
	bool isStatusRegisterWritable() { return _isStatusRegisterWritable; }

	/**
	 * Returns true if WEL register is set.
	 */
	bool isWriteEnabled() {
		return _isWriteEnabled; // no need to ask memory chip for status
		                        // register, as the WEL bit is always 0 on
		                        // startup; so we can just track every change
		                        // of WEL in code
	}

	/**
	 * Parse protection mode from status register.
	 */
	static ProtectionMode getProtectionMode(StatusRegister sr) {
		uint8_t n{static_cast<uint8_t>((sr.BP1 << 1) | (sr.BP0))};
		return static_cast<ProtectionMode>(n);
	}

	/**
	 * Returns current protection mode of memory chip.
	 */
	ProtectionMode getProtectionMode() { return _protectionMode; }

	/**
	 * Sets protection mode of memory chip.
	 */
	void setProtectionMode(ProtectionMode pmode) {
		// return if protection mode already active
		if (_protectionMode == pmode)
			return;

		// modify bp0 and bp1 of old status register
		StatusRegister sr{readStatusRegister()};
		sr.BP0 = static_cast<uint8_t>(pmode) & 0x1;
		sr.BP1 = (static_cast<uint8_t>(pmode) >> 1) & 0x1;

		_beginTransaction();
		writeStatusRegister(sr);
		_endTransaction();

		_protectionMode = pmode;
	}

	/**
	 * Enable writing operations by setting WEL bit in status register. Doing
	 * this explicitly in your code is not strictly necessary but will save a
	 * few CPU cycles for write operations.
	 */
	void enableWrite() {
		_isWriteEnabled = true;
		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WREN);
		_endTransaction();
	}

	/**
	 * Disable writing operations by unsetting WEL bit in status register.
	 */
	void disableWrite() {
		_isWriteEnabled = false;
		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WRDI);
		_endTransaction();
	}

	/**
	 * Read n bytes from address to dst.
	 * TODO: Implement roll-over to 0x0 when end of memory is reached as
	 * specified in the datasheet.
	 */
	bool readBytes(uint8_t *dst, addr_t address, addr_t n) {
		uint8_t buffer[constants::READ_BUFFER_SIZE]{};
		size_t offset{};

		// Out of bounds access check
		if (address + n >= MEMORY_SIZE) {
			return false;
		}

		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_READ);
		_sendAddress(address);

		// Read/copy multiple bytes at a time
		while (n >= constants::READ_BUFFER_SIZE) {
			for (size_t i = 0; i < constants::READ_BUFFER_SIZE; ++i) {
				buffer[i] = SPI.transfer(0x00);
			}
			memcpy(dst + offset, buffer, constants::READ_BUFFER_SIZE);
			offset += constants::READ_BUFFER_SIZE;
			n -= constants::READ_BUFFER_SIZE;
		}
		while (n > 0) {
			dst[offset++] = SPI.transfer(0x00);
		}
		_endTransaction();
		return true;
	}

	/**
	 * Write n bytes from src to address. Warning: Does NOT check protection
	 * mode!
	 */
	bool writeBytes(addr_t address, uint8_t *src, addr_t n) {
		bool oldWelState{_isWriteEnabled};

		// Out of bounds access check
		if (address + n >= MEMORY_SIZE) {
			return false;
		}

		if (!_isWriteEnabled)
			enableWrite();

		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WRITE);
		_sendAddress(address);
		for (addr_t i = 0; i < n; i++) {
			SPI.transfer(src[i]);
		}
		_endTransaction();

		// restore wel status bit
		if (!oldWelState)
			disableWrite();

		return true;
	}

	/**
	 * Put memory chip in sleep mode (very low power consumption).
	 */
	void sleep() {
		if (_isSleeping)
			return;
		_isSleeping = true;

		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_SLEEP);
		_endTransaction();
	}

	/**
	 * Stop sleep mode.
	 */
	void wake() {
		if (!_isSleeping)
			return;

		_isSleeping = false;
		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WAKE);
		_endTransaction();
	}

	/**
	 * Returns true if memory chip is in sleep mode.
	 */
	bool isSleeping() { return _isSleeping; }

	/**
	 * Overwrite every address on the chip with value (default 0xff).
	 * Warning: Does NOT check ProtectionMode and will therefore NOT erase
	 * everything if protection mode != PROT_NONE.
	 */
	void eraseChip(uint8_t value = 0xff) {
		bool oldWelState{_isWriteEnabled};

		if (!_isWriteEnabled)
			enableWrite();

		_beginTransaction();
		SPI.transfer(constants::INSTRUCTION_WRITE);
		_sendAddress(0x0);
		for (addr_t i = 0; i < MEMORY_SIZE; ++i) {
			SPI.transfer(value);
		}
		_endTransaction();

		if (!oldWelState)
			disableWrite();
	}

	/**
	 * Sets protection mode to PROT_NONE and overwrites everything with value
	 * (default 0xff).
	 */
	void eraseFullChip(uint8_t value = 0xff) {
		if (_protectionMode != ProtectionMode::PROT_NONE)
			setProtectionMode(ProtectionMode::PROT_NONE);
		eraseChip(value);
	}
};

} // namespace MR25HXXX

using MR25H128 = MR25HXXX::MR25HXXX<uint16_t, 16384>;   /* 128 Kb */
using MR25H256 = MR25HXXX::MR25HXXX<uint16_t, 32768>;   /* 256 Kb */
using MR25H10 = MR25HXXX::MR25HXXX<uint32_t, 131072UL>; /* 1 Mb */
using MR25H40 = MR25HXXX::MR25HXXX<uint32_t, 524288UL>; /* 4 Mb */