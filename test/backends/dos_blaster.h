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
};
