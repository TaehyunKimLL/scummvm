######################################################################
# Unit/regression tests, based on CxxTest.
# Use the 'test' target to run them.
# Edit TESTS and TESTLIBS to add more tests.
#
######################################################################

TESTS        := $(srcdir)/test/common/*.h \
	$(srcdir)/test/common/compression/*.h \
	$(srcdir)/test/common/formats/*.h \
	$(srcdir)/test/audio/*.h \
	$(srcdir)/test/math/*.h \
	$(srcdir)/test/image/*.h \
	$(srcdir)/test/graphics/svf_build.h \
	$(srcdir)/test/graphics/svf_face.h \
	$(srcdir)/test/graphics/svf_golden.h \
	$(srcdir)/test/graphics/svf_font.h \
	$(srcdir)/test/graphics/svf_aa.h \
	$(srcdir)/test/graphics/hires_text_*.h
TEST_LIBS    :=

# The pure parts of the DOS backend (mode choice, cursors, line repeat, the launcher's text
# handling, ...) run on the host; the DOS build never runs them.
ifneq ($(BACKEND),dos)
TESTS += $(srcdir)/test/backends/dos_*.h $(srcdir)/test/base/command_line_set.h
# test/backends/debug_cmd.h (the --enable-debug-cmd channel; configure writes USE_DEBUG_CMD to config.mk): cxxtestgen ignores #ifdef,
# so the header is only listed when the code is built.
ifdef USE_DEBUG_CMD
TESTS += $(srcdir)/test/backends/debug_cmd.h
TEST_LIBS += backends/events/default/debug-cmd-input.o
endif
# dos_savenames.h runs the real save manager over a temporary folder. default-saves.o asks CloudMan with USE_CLOUD, which
# the runner does not link: there the manager cases are left out (FIXED-BY-READING: no libcurl here to build it).
ifndef USE_CLOUD
TEST_LIBS += backends/saves/default/default-saves.o
DOS_SAVE_TEST_FLAG := -DDOS_SAVE_MANAGER_TEST=1
endif
endif

ifdef POSIX
TEST_LIBS += test/system/null_osystem.o \
	backends/fs/posix/posix-fs-factory.o \
	backends/fs/posix/posix-fs.o \
	backends/fs/posix/posix-iostream.o \
	backends/fs/abstract-fs.o \
	backends/fs/stdiostream.o \
	backends/modular-backend.o
endif

ifdef WIN32
TEST_LIBS += test/system/null_osystem.o \
	backends/fs/windows/windows-fs-factory.o \
	backends/fs/windows/windows-fs.o \
	backends/fs/abstract-fs.o \
	backends/fs/stdiostream.o \
	backends/modular-backend.o \
	backends/platform/sdl/win32/win32_wrapper.o
endif

# The Han/Yeong key names of the keymapper (test/common/keyboard_hangul.h)
TEST_LIBS += backends/keymapper/hardware-input.o

ifdef USE_TINYGL
TESTS += $(srcdir)/test/graphics/tinygl*.h
endif

# libcommon needs libformats and libformats needs libcommon: so libcommon is put twice
TEST_LIBS +=	audio/libaudio.a math/libmath.a common/libcommon.a common/formats/libformats.a common/compression/libcompression.a common/libcommon.a image/libimage.a graphics/libgraphics.a

ifeq ($(ENABLE_WINTERMUTE), STATIC_PLUGIN)
	TESTS += $(srcdir)/test/engines/wintermute/*.h
	TEST_LIBS += engines/wintermute/libwintermute.a
endif

ifeq ($(ENABLE_ULTIMA), STATIC_PLUGIN)
ifdef ENABLE_ULTIMA8
	TESTS += $(srcdir)/test/engines/ultima/ultima8/*/*.h
endif
	TEST_LIBS += engines/ultima/libultima.a
endif

ifeq ($(ENABLE_SCI), STATIC_PLUGIN)
	TESTS += $(srcdir)/test/engines/sci/*.h
	TEST_LIBS += engines/sci/libsci.a graphics/libgraphics.a common/libcommon.a
endif

ifeq ($(ENABLE_AGI), STATIC_PLUGIN)
	TESTS += $(srcdir)/test/engines/agi/*.h
	# The Korean units of the AGI engine, named one by one (not libagi.a, so
	# nothing of the engine is pulled in): words.o needs six engine symbols,
	# which agi_test_stubs.o defines and the tests never call.
	TEST_LIBS += engines/agi/textcells.o engines/agi/textmode.o engines/agi/translation.o \
		engines/agi/hirestext.o engines/agi/rgb_screen.o engines/agi/hangulline.o engines/agi/korparse.o \
		engines/agi/saidscan.o engines/agi/saved_strings.o engines/agi/words.o test/engines/agi/agi_test_stubs.o \
		graphics/libgraphics.a common/libcommon.a
endif

ifeq ($(ENABLE_SCUMM), STATIC_PLUGIN)
	TESTS += $(srcdir)/test/engines/scumm/*.h
	TEST_LIBS += engines/scumm/libscumm.a graphics/libgraphics.a common/libcommon.a
endif

ifeq ($(ENABLE_TWINE), STATIC_PLUGIN)
	TESTS += $(srcdir)/test/engines/twine/*.h
	TEST_LIBS += engines/twine/libtwine.a
endif

# graphics/hires_text/hires_files.cpp reads font archives with makeZipArchive(); the libraries above come before it in the link order.
TEST_LIBS += common/compression/libcompression.a common/libcommon.a

#
TEST_FLAGS   := --runner=StdioPrinter --no-std --no-eh
TEST_CFLAGS  := $(CFLAGS) -I$(srcdir)/test/cxxtest
TEST_LDFLAGS := $(LDFLAGS) $(LIBS)
TEST_CXXFLAGS  := $(filter-out -Wglobal-constructors,$(CXXFLAGS))
TEST_CXXFLAGS += -Wno-self-assign-overloaded $(DOS_SAVE_TEST_FLAG)

ifdef WIN32
TEST_LDFLAGS := $(filter-out -mwindows,$(TEST_LDFLAGS))
endif

ifdef N64
TEST_LDFLAGS := $(filter-out -mno-crt0,$(TEST_LDFLAGS))
endif

ifdef PSP
TEST_LIBS += backends/platform/psp/memory.o \
	backends/platform/psp/mp3.o \
	backends/platform/psp/trace.o
endif

# Enable this to get an X11 GUI for the error reporter.
#TEST_FLAGS   += --gui=X11Gui
#TEST_LDFLAGS += -L/usr/X11R6/lib -lX11


test: test/runner
	./test/runner
test/runner: test/runner.cpp $(TEST_LIBS) copy-dat
	+$(QUIET_CXX)$(LD) $(TEST_CXXFLAGS) $(CPPFLAGS) $(TEST_CFLAGS) -o $@ test/runner.cpp $(TEST_LIBS) $(TEST_LDFLAGS)
test/runner.cpp: $(TESTS) $(srcdir)/test/module.mk
	@mkdir -p test
	$(srcdir)/test/cxxtest/bin/cxxtestgen $(TEST_FLAGS) -o $@ $+

clean: clean-test
clean-test:
	-$(RM) test/runner.cpp test/runner test/engine-data/encoding.dat test/system/null_osystem.o
	-rmdir test/engine-data
	-rmdir test/dos-savenames-tmp
	-$(RM) test/hires-defaults-edit.ini

test/engine-data/encoding.dat: $(srcdir)/dists/engine-data/encoding.dat
	$(MKDIR) test/engine-data
	$(CP) $(srcdir)/dists/engine-data/encoding.dat test/engine-data/encoding.dat

copy-dat: test/engine-data/encoding.dat

.PHONY: test clean-test copy-dat
