#include <cxxtest/TestSuite.h>
#include "backends/platform/dos/blaster.h"

class DosBlasterTestSuite : public CxxTest::TestSuite {
public:
	void test_all_fields_parsed() {
		DOS::BlasterConfig c = DOS::parseBlaster("A220 I7 D1 H5 P330 T6");
		TS_ASSERT_EQUALS(c.port, 0x220);
		TS_ASSERT_EQUALS(c.irq, 7);
		TS_ASSERT_EQUALS(c.dma, 1);
		TS_ASSERT_EQUALS(c.hdma, 5);
		TS_ASSERT_EQUALS(c.mpu, 0x330);
		TS_ASSERT_EQUALS(c.type, 6);
		TS_ASSERT_EQUALS(c.present, true);
	}

	void test_lowercase_tags_and_hex() {
		DOS::BlasterConfig c = DOS::parseBlaster("a240 p300");
		TS_ASSERT_EQUALS(c.port, 0x240);
		TS_ASSERT_EQUALS(c.mpu, 0x300);
		TS_ASSERT_EQUALS(c.present, true);
		// Fields not mentioned keep their defaults.
		TS_ASSERT_EQUALS(c.irq, 5);
		TS_ASSERT_EQUALS(c.dma, 1);
		TS_ASSERT_EQUALS(c.hdma, -1);
		TS_ASSERT_EQUALS(c.type, 0);
	}

	void test_null_string_gives_defaults_and_not_present() {
		DOS::BlasterConfig c = DOS::parseBlaster(nullptr);
		DOS::BlasterConfig def;
		TS_ASSERT_EQUALS(c.port, def.port);
		TS_ASSERT_EQUALS(c.irq, def.irq);
		TS_ASSERT_EQUALS(c.dma, def.dma);
		TS_ASSERT_EQUALS(c.hdma, def.hdma);
		TS_ASSERT_EQUALS(c.mpu, def.mpu);
		TS_ASSERT_EQUALS(c.type, def.type);
		TS_ASSERT_EQUALS(c.present, false);
	}

	void test_empty_string_gives_defaults_but_is_present() {
		DOS::BlasterConfig c = DOS::parseBlaster("");
		DOS::BlasterConfig def;
		TS_ASSERT_EQUALS(c.port, def.port);
		TS_ASSERT_EQUALS(c.irq, def.irq);
		TS_ASSERT_EQUALS(c.dma, def.dma);
		TS_ASSERT_EQUALS(c.hdma, def.hdma);
		TS_ASSERT_EQUALS(c.mpu, def.mpu);
		TS_ASSERT_EQUALS(c.type, def.type);
		TS_ASSERT_EQUALS(c.present, true);
	}

	void test_bad_hex_digit_keeps_default_port() {
		// "G" is not a hex digit, so the whole A-field is malformed and the
		// port stays at its default instead of parsing a truncated "22".
		DOS::BlasterConfig c = DOS::parseBlaster("A22G");
		TS_ASSERT_EQUALS(c.port, 0x220);
		TS_ASSERT_EQUALS(c.present, true);
	}

	void test_unknown_token_is_ignored() {
		DOS::BlasterConfig c = DOS::parseBlaster("Z99 A210");
		TS_ASSERT_EQUALS(c.port, 0x210);
		TS_ASSERT_EQUALS(c.irq, 5);
	}

	void test_extra_whitespace_between_tokens() {
		DOS::BlasterConfig c = DOS::parseBlaster("  A220   I7  ");
		TS_ASSERT_EQUALS(c.port, 0x220);
		TS_ASSERT_EQUALS(c.irq, 7);
	}

	// The signal handler masks a DMA channel only when BLASTER names one: the default channel 1 would mask another device's.
	void test_dma_set_only_with_a_d_token() {
		TS_ASSERT(!DOS::parseBlaster("A220 I7").dmaSet);
		TS_ASSERT(!DOS::parseBlaster("").dmaSet);
		TS_ASSERT(!DOS::parseBlaster(nullptr).dmaSet);
		TS_ASSERT(!DOS::parseBlaster("A220 Dx").dmaSet);	// a malformed D leaves the default
		TS_ASSERT(DOS::parseBlaster("A220 D3").dmaSet);
		TS_ASSERT_EQUALS(DOS::parseBlaster("a220 d0 h5").dma, 0);
		TS_ASSERT(DOS::parseBlaster("d1").dmaSet);
	}

	// Values no card has are ignored, a later duplicate that is invalid does not overwrite a valid one (SDL3's reading), and
	// I2 is the cascade: the card's line is IRQ 9.
	void test_range_checks_and_duplicates() {
		TS_ASSERT_EQUALS(DOS::parseBlaster("A220 I5 D1 H5 H9").hdma, 5);	// H9 ignored: DMA 5 stays maskable
		TS_ASSERT_EQUALS(DOS::parseBlaster("A10220").port, 0x220);	// not truncated to 0x0220: the default stays
		TS_ASSERT_EQUALS(DOS::parseBlaster("A10220").port, DOS::BlasterConfig().port);
		TS_ASSERT_EQUALS(DOS::parseBlaster("A235").port, DOS::BlasterConfig().port);	// not a multiple of 16
		TS_ASSERT_EQUALS(DOS::parseBlaster("A100").port, DOS::BlasterConfig().port);	// below 0x200
		TS_ASSERT_EQUALS(DOS::parseBlaster("I99").irq, DOS::BlasterConfig().irq);
		TS_ASSERT(!DOS::parseBlaster("D2").dmaSet);	// the floppy's channel
		TS_ASSERT(!DOS::parseBlaster("D4").dmaSet);
		TS_ASSERT_EQUALS(DOS::parseBlaster("H3").hdma, -1);
		TS_ASSERT_EQUALS(DOS::blasterIrqLine(2), 9);
		TS_ASSERT_EQUALS(DOS::blasterIrqLine(7), 7);
		TS_ASSERT_EQUALS(DOS::irqVector(DOS::blasterIrqLine(2)), 0x71);
		TS_ASSERT_EQUALS(DOS::irqVector(7), 0x0F);
		TS_ASSERT_EQUALS(DOS::irqVector(10), 0x72);
	}

	// SDL3's rule for the IRQ token, written again here from SDL_dosaudio_sb.c: 0-15, not 0 timer, 1 keyboard, 4 COM1,
	// 6 floppy, 8 RTC, 13 FPU. Every string of the table is read the way SDL3 reads it.
	void test_reservedIrqsMatchSdl3() {
		for (int irq = -1; irq <= 17; ++irq) {
			const bool sdl3 = irq >= 0 && irq <= 15 && !(irq == 0 || irq == 1 || irq == 4 || irq == 6 || irq == 8 || irq == 13);
			TS_ASSERT_EQUALS(DOS::blasterIrqAllowed(irq), sdl3);
		}
		static const char *const rejected[] = { "A220 I0 D1", "A220 I1 D1", "A220 I4 D1", "A220 I6 D1", "A220 I8 D1", "A220 I13 D1",
			"A220 I16 D1", "A220 I99 D1", "A220 I5 I0 D1", "A220 I5 I1 D1" };
		for (unsigned i = 0; i < sizeof(rejected) / sizeof(*rejected); ++i) {
			const DOS::BlasterConfig c = DOS::parseBlaster(rejected[i]);
			const bool again = i >= 8;	// a valid I5 first, the reserved one after: the reserved one is ignored, I5 stays
			TS_ASSERT_EQUALS(c.irqSet, again);
			TS_ASSERT_EQUALS(c.irq, 5);	// never the reserved line
			TS_ASSERT_EQUALS(c.sdlWouldOpen(), again);
		}
		static const int accepted[] = { 2, 3, 5, 7, 9, 10, 11, 12, 14, 15 };
		for (unsigned i = 0; i < sizeof(accepted) / sizeof(*accepted); ++i) {
			char buf[32];
			snprintf(buf, sizeof(buf), "A220 I%d D1", accepted[i]);
			const DOS::BlasterConfig c = DOS::parseBlaster(buf);
			TS_ASSERT(c.irqSet && c.sdlWouldOpen());
			TS_ASSERT_EQUALS(c.irq, accepted[i]);
			// the vector the selftests chain onto is never the timer (8), the keyboard (9 is IRQ1's: only I2 -> 9 is the card's)
			const int vec = DOS::irqVector(DOS::blasterIrqLine(c.irq));
			TS_ASSERT(vec != 0x08 && vec != 0x0C && vec != 0x0E && vec != 0x70 && vec != 0x75);
			if (accepted[i] != 2)
				TS_ASSERT(vec != 0x09);
		}
	}

	// SDL3 has no defaults: a card needs a valid A, a valid I and a D or an H.
	void test_sdlWouldOpenNeedsEveryField() {
		TS_ASSERT(DOS::parseBlaster("A220 I7 D1").sdlWouldOpen());
		TS_ASSERT(DOS::parseBlaster("A220 I7 H5").sdlWouldOpen());
		TS_ASSERT(DOS::parseBlaster("A220 I7 D1 H5 T6").sdlWouldOpen());
		TS_ASSERT(!DOS::parseBlaster("I7 D1").sdlWouldOpen());
		TS_ASSERT(!DOS::parseBlaster("A220 D1").sdlWouldOpen());
		TS_ASSERT(!DOS::parseBlaster("A220 I7").sdlWouldOpen());
		TS_ASSERT(!DOS::parseBlaster("A235 I7 D1").sdlWouldOpen());
		TS_ASSERT(!DOS::parseBlaster("A220 I7 D2").sdlWouldOpen());
		TS_ASSERT(!DOS::parseBlaster("").sdlWouldOpen());
		TS_ASSERT(!DOS::parseBlaster(nullptr).sdlWouldOpen());
	}

	// A number that does not fit in 32 bits is not a value (it wrapped to a valid one before).
	void test_overflowIsRejected() {
		DOS::BlasterConfig c = DOS::parseBlaster("A100000220 I7 D1");
		TS_ASSERT(!c.portSet);
		TS_ASSERT_EQUALS(c.port, 0x220);
		c = DOS::parseBlaster("A220 I7 D1 H4294967301");
		TS_ASSERT_EQUALS(c.hdma, -1);
		c = DOS::parseBlaster("A220 I4294967303 D1");
		TS_ASSERT(!c.irqSet);
		uint32 v = 7;
		TS_ASSERT(!DOS::BlasterDetail::parseHex("100000000", v));
		TS_ASSERT(!DOS::BlasterDetail::parseDec("4294967296", v));
		TS_ASSERT_EQUALS(v, 7u);	// untouched
		TS_ASSERT(DOS::BlasterDetail::parseHex("FFFFFFFF", v));
		TS_ASSERT_EQUALS(v, 0xFFFFFFFFu);
		TS_ASSERT(DOS::BlasterDetail::parseDec("4294967295", v));
		TS_ASSERT_EQUALS(v, 0xFFFFFFFFu);
		// Independent model: every 1-9 digit hex and decimal string up to 12 digits, from a 64-bit parse.
		unsigned long long seed = 88172645463325252ull;
		for (int n = 0; n < 20000; ++n) {
			seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17;
			char dec[24], hex[24];
			const unsigned long long x = seed >> (seed % 40);
			snprintf(dec, sizeof(dec), "%llu", x);
			snprintf(hex, sizeof(hex), "%llX", x);
			uint32 o = 0;
			TS_ASSERT_EQUALS(DOS::BlasterDetail::parseDec(dec, o), x <= 0xFFFFFFFFull);
			if (x <= 0xFFFFFFFFull)
				TS_ASSERT_EQUALS((unsigned long long)o, x);
			TS_ASSERT_EQUALS(DOS::BlasterDetail::parseHex(hex, o), x <= 0xFFFFFFFFull);
			if (x <= 0xFFFFFFFFull)
				TS_ASSERT_EQUALS((unsigned long long)o, x);
		}
	}
};
