#include <cxxtest/TestSuite.h>

#include "common/scummsys.h"

#ifdef USE_DEBUG_CMD

#include "backends/events/default/debug-cmd.h"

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
