#include <cxxtest/TestSuite.h>

#include "common/scummsys.h"

#ifdef USE_DEBUG_CMD

#include "backends/events/default/debug-cmd.h"

#include <errno.h>

class DebugCmdTestSuite : public CxxTest::TestSuite {
public:
	void test_parseKey() {
		Common::KeyState k;
		TS_ASSERT(Common::DebugCmd::parseKey("return", k));
		TS_ASSERT_EQUALS(k.keycode, Common::KEYCODE_RETURN);
		TS_ASSERT_EQUALS(k.ascii, 13);
		TS_ASSERT(Common::DebugCmd::parseKey("Ctrl+Alt+F5", k));
		TS_ASSERT_EQUALS(k.keycode, Common::KEYCODE_F5);
		TS_ASSERT(k.flags & Common::KBD_CTRL);
		TS_ASSERT(k.flags & Common::KBD_ALT);
		TS_ASSERT(Common::DebugCmd::parseKey("shift+a", k));
		TS_ASSERT_EQUALS(k.keycode, Common::KEYCODE_a);
		TS_ASSERT_EQUALS(k.ascii, 'A');
		TS_ASSERT(Common::DebugCmd::parseKey("7", k));
		TS_ASSERT_EQUALS(k.keycode, Common::KEYCODE_7);
		TS_ASSERT(!Common::DebugCmd::parseKey("nosuchkey", k));
		TS_ASSERT(!Common::DebugCmd::parseKey("", k));
	}

	void test_keyEventsAreDownThenUp() {
		Common::KeyState k;
		Common::DebugCmd::parseKey("escape", k);
		Common::Array<Common::Event> ev;
		Common::DebugCmd::keyEvents(k, ev);
		TS_ASSERT_EQUALS(ev.size(), 2u);
		TS_ASSERT_EQUALS(ev[0].type, Common::EVENT_KEYDOWN);
		TS_ASSERT_EQUALS(ev[1].type, Common::EVENT_KEYUP);
	}

	void test_imeSyllables() {
		Common::Array<Common::Event> ev;
		Common::DebugCmd::imeEvents("\xEB\xB3\xB4\xEB\x8B\xA4", ev);	// 보다
		TS_ASSERT_EQUALS(ev.size(), 4u);
		TS_ASSERT_EQUALS(ev[0].kbd.keycode, Common::KEYCODE_INVALID);
		TS_ASSERT_EQUALS(ev[0].kbd.ascii, 0xBCF4);
		TS_ASSERT_EQUALS(ev[2].kbd.ascii, 0xB2E4);
	}

	void test_lineBufferNulAndLongLines() {
		Common::LineBuffer b;
		Common::String line;
		bool tooLong;
		const char nul[] = { 'e', 'c', 'h', 'o', ' ', 'a', 0, 'b', '\n', 'k', 'e', 'y', '\n' };
		b.add(nul, sizeof(nul));
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong);
		TS_ASSERT_EQUALS(line, "echo a b");	// the NUL did not end the channel
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT_EQUALS(line, "key");
		TS_ASSERT(!b.next(line, tooLong));
		// a partial line stays until its end
		b.add("ec", 2);
		TS_ASSERT(!b.next(line, tooLong));
		b.add("ho x\n", 5);
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT_EQUALS(line, "echo x");
		// a line over the limit is dropped once, up to its newline; the next line is fine
		Common::String big(Common::LineBuffer::kMaxLine + 100, 'a');
		b.add(big.c_str(), big.size());
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(tooLong);
		TS_ASSERT(!b.next(line, tooLong));
		b.add("more junk\nkey a\n", 17);
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong);
		TS_ASSERT_EQUALS(line, "key a");
	}

	// The cap is per line: a backlog of short lines is not thrown away, and a dropped line is reported even when its newline
	// arrives in the same write.
	void test_lineCapIsPerLineNotPerBuffer() {
		Common::LineBuffer b;
		Common::String line, all;
		for (int i = 0; i < 12000; ++i)
			all += Common::String::format("echo n%d\n", i);
		TS_ASSERT(all.size() > 2 * (uint)Common::LineBuffer::kMaxLine);
		b.add(all.c_str(), all.size());
		bool tooLong;
		int got = 0;
		while (b.next(line, tooLong)) {
			TS_ASSERT(!tooLong);
			TS_ASSERT_EQUALS(line, Common::String::format("echo n%d", got));
			++got;
		}
		TS_ASSERT_EQUALS(got, 12000);
	}

	void test_longLineWithItsNewlineInOneWriteIsReported() {
		Common::LineBuffer b;
		Common::String line, big(Common::LineBuffer::kMaxLine + 1, 'a');
		big += "\nkey a\n";
		b.add(big.c_str(), big.size());
		bool tooLong;
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(tooLong);
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong);
		TS_ASSERT_EQUALS(line, "key a");
		TS_ASSERT(!b.next(line, tooLong));
		// two long lines are reported twice
		Common::String two = big + big;
		b.add(two.c_str(), two.size());
		int errors = 0;
		while (b.next(line, tooLong))
			errors += tooLong ? 1 : 0;
		TS_ASSERT_EQUALS(errors, 2);
		// a line of exactly the limit is kept
		Common::String ok(Common::LineBuffer::kMaxLine, 'b');
		ok += "\n";
		b.add(ok.c_str(), ok.size());
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong);
		TS_ASSERT_EQUALS(line.size(), (uint)Common::LineBuffer::kMaxLine);
	}

	void test_dropIsReportedInOrder() {
		Common::LineBuffer b;
		Common::String in = "echo first\n" + Common::String(70000, 'a') + "\necho third\necho fourth\n";
		b.add(in.c_str(), in.size());
		Common::String line;
		bool tooLong;
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong && line == "echo first");
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(tooLong);
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong && line == "echo third");
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong && line == "echo fourth");
		TS_ASSERT(!b.next(line, tooLong));
		// a typed \1 is not mistaken for a drop
		const char junk[] = "\1\n";
		b.add(junk, 2);
		TS_ASSERT(b.next(line, tooLong));
		TS_ASSERT(!tooLong);
	}

	void test_openErrorClassifier() {
		TS_ASSERT(Common::DebugCmd::openErrorIsPermanent(ELOOP));
		TS_ASSERT(Common::DebugCmd::openErrorIsPermanent(ENXIO));
		TS_ASSERT(Common::DebugCmd::openErrorIsPermanent(EACCES));
		TS_ASSERT(Common::DebugCmd::openErrorIsPermanent(ENOTDIR));
		TS_ASSERT(!Common::DebugCmd::openErrorIsPermanent(ENOENT));
		TS_ASSERT(!Common::DebugCmd::openErrorIsPermanent(EMFILE));
		TS_ASSERT(!Common::DebugCmd::openErrorIsPermanent(ENFILE));
		TS_ASSERT(!Common::DebugCmd::openErrorIsPermanent(EINTR));
	}

	void test_parseIntArg() {
		int v = -1;
		TS_ASSERT(Common::parseIntArg("0", 0, 999, v) && v == 0);
		TS_ASSERT(Common::parseIntArg("999", 0, 999, v) && v == 999);
		TS_ASSERT(Common::parseIntArg("-5", -32768, 32767, v) && v == -5);
		TS_ASSERT(!Common::parseIntArg("1000", 0, 999, v));
		TS_ASSERT(!Common::parseIntArg("", 0, 999, v));
		TS_ASSERT(!Common::parseIntArg("12x", 0, 999, v));
		TS_ASSERT(!Common::parseIntArg("x12", 0, 999, v));
		TS_ASSERT(!Common::parseIntArg("99999999999999999999", 0, 999, v));
		TS_ASSERT(!Common::parseIntArg("-1", 0, 999, v));
	}

	void test_numericArgsAreChecked() {
		Common::Array<Common::Event> ev;
		Common::String r;
		TS_ASSERT(Common::DebugCmd::runInput("click", "40000 5", ev, r));
		TS_ASSERT(r.hasPrefix("error:"));
		TS_ASSERT(Common::DebugCmd::runInput("move", "a b", ev, r));
		TS_ASSERT(r.hasPrefix("error:"));
		TS_ASSERT(Common::DebugCmd::runInput("custom", "70000", ev, r));
		TS_ASSERT(r.hasPrefix("error:"));
		TS_ASSERT(Common::DebugCmd::runInput("custom", "-1", ev, r));
		TS_ASSERT(r.hasPrefix("error:"));
		TS_ASSERT_EQUALS(ev.size(), 0u);
		TS_ASSERT(Common::DebugCmd::runInput("move", "-3 7", ev, r));
		TS_ASSERT_EQUALS(r, "ok");
		TS_ASSERT_EQUALS(ev[0].mouse.x, -3);
	}

	void test_inputCommands() {
		Common::Array<Common::Event> ev;
		Common::String r;
		TS_ASSERT(Common::DebugCmd::runInput("echo", "hello  world", ev, r));
		TS_ASSERT_EQUALS(r, "hello  world");
		TS_ASSERT(Common::DebugCmd::runInput("key", "return", ev, r));
		TS_ASSERT_EQUALS(r, "ok");
		TS_ASSERT_EQUALS(ev.size(), 2u);
		TS_ASSERT(Common::DebugCmd::runInput("key", "nosuch", ev, r));
		TS_ASSERT(r.hasPrefix("error"));
		ev.clear();
		TS_ASSERT(Common::DebugCmd::runInput("text", "Hi 1", ev, r));
		TS_ASSERT_EQUALS(ev.size(), 8u);	// H i space 1, down+up each
		TS_ASSERT_EQUALS(ev[0].kbd.ascii, 'H');
		ev.clear();
		TS_ASSERT(Common::DebugCmd::runInput("click", "10 20 r", ev, r));
		TS_ASSERT_EQUALS(ev.size(), 3u);
		TS_ASSERT_EQUALS(ev[0].type, Common::EVENT_MOUSEMOVE);
		TS_ASSERT_EQUALS(ev[1].type, Common::EVENT_RBUTTONDOWN);
		TS_ASSERT_EQUALS(ev[2].mouse.y, 20);
		ev.clear();
		TS_ASSERT(Common::DebugCmd::runInput("custom", "1", ev, r));
		TS_ASSERT_EQUALS(ev[0].type, Common::EVENT_CUSTOM_ENGINE_ACTION_START);
		TS_ASSERT_EQUALS(ev[0].customType, 1);
		TS_ASSERT(Common::DebugCmd::runInput("click", "10", ev, r));
		TS_ASSERT(r.hasPrefix("error"));
		TS_ASSERT(!Common::DebugCmd::runInput("shot", "x.png", ev, r));	// engine commands are not input commands
	}
};

#endif
