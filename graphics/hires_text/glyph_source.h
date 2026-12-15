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

#ifndef GRAPHICS_HIRES_TEXT_GLYPH_SOURCE_H
#define GRAPHICS_HIRES_TEXT_GLYPH_SOURCE_H

#include "common/array.h"
#include "common/noncopyable.h"
#include "common/rect.h"
#include "common/types.h"

#include "graphics/hires_text/svfchain.h"

namespace Graphics {

/**
 * One face at one size, as the hi-res text draws it: a run of SVF faces (SvfRunSource) or, later, one TrueType face.
 * Code points, not UTF-8; lengths in plane pixels after scaling (docs/korean/plans/P10-truetype-opentype.md, 3.1).
 */
class HiResGlyphSource : Common::NonCopyable {
public:
	virtual ~HiResGlyphSource() {}

	virtual bool has(uint32 cp) const = 0;
	virtual int getAscent() const = 0;
	virtual int getDescent() const = 0;
	virtual int getCellHeight() const = 0;
	virtual int getMaxCellWidth() const = 0;
	/**
	 * advance=font of @p cp (0 for a combining mark). Any code point may be asked, also one this source does not have (a
	 * single-source chain asks the source directly): a code point the source has no glyph for advances getMissingAdvance()
	 * (a TrueType source: glyph index 0, .notdef, a code point outside the cmap, or a glyph that failed to load; the glyph is never drawn).
	 *
	 * One exception is deliberate: an SVF run encodes @p cp to UTF-8 for its SvfChain, and a value that is not a Unicode
	 * scalar (a surrogate, above U+10FFFF) becomes the bytes the SVF walker always met, which it draws as U+FFFD where the
	 * run has that glyph and otherwise skips: advance 0, not the missing advance. HiResFontSet::substitute() maps such a
	 * value to U+FFFD before it reaches a source where the chain has the glyph, so a font set advances the same as before
	 * T1 (the byte-identity gate). A TrueType source answers the missing advance for them too.
	 */
	virtual int getAdvance(uint32 cp) const = 0;
	/** What a code point no source has advances when this source is the last of its chain. */
	virtual int getMissingAdvance() const = 0;
	/** Anti-aliased (bpp > 1) rather than 1 bpp. */
	virtual bool isCoverage() const = 0;
	/** Draws @p cp; a code point this source does not have draws nothing. */
	virtual void drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
	                          const Common::Rect *clip) const = 0;

	/**
	 * Inspection for tests and engines (a source is not always made of SVF faces): the faces this source is made of, their
	 * bits per pixel and their load status. Every source answers for itself (a TrueType source is one face of 8-bit coverage).
	 */
	virtual uint getFaceCount() const = 0;
	virtual uint getFaceBpp(uint face) const = 0;
	virtual int getFaceStatus(uint face) const = 0;
	/** The SvfChain of an SVF run; nullptr for any other source. */
	virtual const SvfChain *getSvfRun() const { return nullptr; }
};

/**
 * A run of SVF faces: one SvfChain, so the missing advance, the syllable cache, the jamo composition and the scale are the
 * chain's own. The code point is encoded to UTF-8 for it.
 */
class SvfRunSource : public HiResGlyphSource {
public:
	/** Takes @p chain, which must have at least one face, with @p dispose. */
	SvfRunSource(SvfChain *chain, DisposeAfterUse::Flag dispose);
	~SvfRunSource() override;

	bool has(uint32 cp) const override;
	int getAscent() const override;
	int getDescent() const override;
	int getCellHeight() const override;
	int getMaxCellWidth() const override;
	int getAdvance(uint32 cp) const override;
	int getMissingAdvance() const override;
	bool isCoverage() const override;
	void drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
	                  const Common::Rect *clip) const override;
	uint getFaceCount() const override;
	uint getFaceBpp(uint face) const override;
	int getFaceStatus(uint face) const override;
	const SvfChain *getSvfRun() const override { return _chain; }

private:
	SvfChain *_chain;
	DisposeAfterUse::Flag _dispose;
};

/**
 * The faces of one plan chain, in order: each code point comes from the first source that has it (the svf_chain rule). A
 * code point no source has advances the last source's missing advance.
 */
class HiResSourceChain : Common::NonCopyable {
public:
	HiResSourceChain();
	~HiResSourceChain();

	/** Appends @p source; the chain deletes it with DisposeAfterUse::YES. */
	void addSource(HiResGlyphSource *source, DisposeAfterUse::Flag dispose);
	uint getSourceCount() const { return _sources.size(); }
	const HiResGlyphSource *getSource(uint i) const { return _sources[i]; }

	bool has(uint32 cp) const;
	/** The first source that has @p cp; nullptr when none does. */
	const HiResGlyphSource *sourceFor(uint32 cp) const;
	int getAdvance(uint32 cp) const;

	/** The maximum over the sources (0 for none). */
	int getAscent() const;
	int getDescent() const;
	int getCellHeight() const;
	int getMaxCellWidth() const;
	/** Any source is anti-aliased. */
	bool isCoverage() const;

	/** Draws @p cp with the source that has it; a code point no source has draws nothing. */
	void drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
	                  const Common::Rect *clip = nullptr) const;

	/** The faces of all sources together (an SVF run counts its faces, any other source one). */
	uint getFaceCount() const;
	uint getFaceBpp(uint face) const;
	int getFaceStatus(uint face) const;
	/** The SvfChain of source @p i when it is an SVF run, else nullptr. */
	const SvfChain *getSvfRun(uint i) const { return _sources[i]->getSvfRun(); }

private:
	Common::Array<HiResGlyphSource *> _sources;
	Common::Array<DisposeAfterUse::Flag> _dispose;
};

} // End of namespace Graphics

#endif
