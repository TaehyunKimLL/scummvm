/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef BACKENDS_PLATFORM_DOS_BLASTER_H
#define BACKENDS_PLATFORM_DOS_BLASTER_H

#include "common/scummsys.h"

namespace DOS {

/**
 * The settings carried by the BLASTER environment variable, e.g.
 * "A220 I7 D1 H5 P330 T6". Unset/unrecognised fields keep the Sound
 * Blaster defaults below.
 */
struct BlasterConfig {
	uint16 port = 0x220;
	int irq = 5;
	int dma = 1;
	int hdma = -1;
	bool dmaSet = false;	///< a D token was read (dma is the card's, not the default)
	uint16 mpu = 0x330;
	int type = 0;
	bool present = false;
	bool portSet = false;	///< a valid A token was read (port is the card's, not the default)
	bool irqSet = false;	///< a valid I token was read (irq is the card's, not the default)

	/**
	 * Whether SDL3's Sound Blaster driver finds a card in this variable: it has no defaults, so it needs a valid A and a
	 * valid I and a D or an H (SDL_dosaudio_sb.c, IsSoundBlasterPresent()). Code that hooks the card's interrupt on its
	 * own (the selftests) hooks nothing when SDL3 would not open the card.
	 */
	bool sdlWouldOpen() const {
		return portSet && irqSet && (dmaSet || hdma >= 0);
	}
};

/**
 * The IRQ numbers SDL3 takes from BLASTER (SDL_dosaudio_sb.c): 0-15 except the lines the PC uses itself (0 timer, 1 keyboard,
 * 4 COM1, 6 floppy, 8 RTC, 13 FPU). I2 is allowed (the cascade: the card's line arrives as 9, see blasterIrqLine()).
 */
inline bool blasterIrqAllowed(int irq) {
	return irq >= 0 && irq <= 15 && irq != 0 && irq != 1 && irq != 4 && irq != 6 && irq != 8 && irq != 13;
}

namespace BlasterDetail {

inline bool isDecDigit(char c) {
	return c >= '0' && c <= '9';
}

inline bool isHexDigit(char c) {
	return isDecDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

inline int hexDigitValue(char c) {
	if (isDecDigit(c))
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return c - 'A' + 10;
}

/**
 * Parses the NUL-terminated digit string @p digits as hex (base 16) into
 * *out. Returns false (leaving *out untouched) if it is empty or contains
 * any character that is not a hex digit or does not fit in 32 bits (it must not wrap to a small value).
 */
inline bool parseHex(const char *digits, uint32 &out) {
	if (digits[0] == '\0')
		return false;
	uint32 v = 0;
	for (const char *p = digits; *p != '\0'; ++p) {
		if (!isHexDigit(*p))
			return false;
		const uint32 d = (uint32)hexDigitValue(*p);
		if (v > (0xFFFFFFFFu - d) / 16)
			return false;	// does not fit in 32 bits: not a value (it would wrap to a small one)
		v = v * 16 + d;
	}
	out = v;
	return true;
}

/**
 * Parses the NUL-terminated digit string @p digits as decimal into *out.
 * Returns false (leaving *out untouched) if it is empty or contains any
 * character that is not a decimal digit or does not fit in 32 bits.
 */
inline bool parseDec(const char *digits, uint32 &out) {
	if (digits[0] == '\0')
		return false;
	uint32 v = 0;
	for (const char *p = digits; *p != '\0'; ++p) {
		if (!isDecDigit(*p))
			return false;
		const uint32 d = (uint32)(*p - '0');
		if (v > (0xFFFFFFFFu - d) / 10)
			return false;
		v = v * 10 + d;
	}
	out = v;
	return true;
}

} // End of namespace BlasterDetail

/**
 * Parses a BLASTER-style environment string: whitespace-separated tokens,
 * each a one-letter tag (A/I/D/H/P/T, case-insensitive) followed by a
 * number (hex for A and P, decimal for the rest). Unknown tags are
 * ignored; a tag whose number is malformed (empty or with an invalid
 * digit) leaves that field at its default. @p s == nullptr yields
 * defaults with present == false; any other string (including empty)
 * yields present == true.
 */
inline BlasterConfig parseBlaster(const char *s) {
	BlasterConfig cfg;
	if (s == nullptr)
		return cfg;
	cfg.present = true;

	size_t i = 0;
	while (s[i] != '\0') {
		while (s[i] == ' ' || s[i] == '\t')
			++i;
		if (s[i] == '\0')
			break;

		size_t start = i;
		while (s[i] != '\0' && s[i] != ' ' && s[i] != '\t')
			++i;
		size_t len = i - start;
		if (len < 2)
			continue; // Tag with no digits at all.

		char tag = s[start];
		if (tag >= 'a' && tag <= 'z')
			tag = (char)(tag - ('a' - 'A'));

		char digits[32];
		size_t digitLen = len - 1;
		if (digitLen >= sizeof(digits))
			continue; // Absurdly long token; not a real field.
		memcpy(digits, s + start + 1, digitLen);
		digits[digitLen] = '\0';

		uint32 v = 0;
		switch (tag) {
		// A value no Sound Blaster has is ignored (the field keeps its earlier value, as SDL3's reading does for a duplicate
		// token): a port is 0x200-0x2F0 in steps of 16, an IRQ that SDL3 takes (blasterIrqAllowed()), the 8-bit DMA channel 0, 1 or 3, the 16-bit one 5-7.
		case 'A':
			if (BlasterDetail::parseHex(digits, v) && v >= 0x200 && v <= 0x2F0 && (v & 0xF) == 0)
				cfg.port = (uint16)v, cfg.portSet = true;
			break;
		case 'I':
			if (BlasterDetail::parseDec(digits, v) && blasterIrqAllowed((int)v))
				cfg.irq = (int)v, cfg.irqSet = true;
			break;
		case 'D':
			if (BlasterDetail::parseDec(digits, v) && (v == 0 || v == 1 || v == 3))
				cfg.dma = (int)v, cfg.dmaSet = true;
			break;
		case 'H':
			if (BlasterDetail::parseDec(digits, v) && v >= 5 && v <= 7)
				cfg.hdma = (int)v;
			break;
		case 'P':
			if (BlasterDetail::parseHex(digits, v))
				cfg.mpu = (uint16)v;
			break;
		case 'T':
			if (BlasterDetail::parseDec(digits, v))
				cfg.type = (int)v;
			break;
		default:
			break; // Unknown tag; ignore.
		}
	}

	return cfg;
}

/**
 * The PIC line a card's BLASTER IRQ arrives on: IRQ 2 is the slave cascade, cards that say I2 raise IRQ 9 (what SDL3 hooks).
 */
inline int blasterIrqLine(int irq) {
	return irq == 2 ? 9 : irq;
}

/** The interrupt vector of PIC line @p line (0-15). */
inline int irqVector(int line) {
	return line < 8 ? 8 + line : 0x70 + line - 8;
}

} // End of namespace DOS

#endif
