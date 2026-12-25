// This file is part of Search++ (a plugin for Notepad++),
// Copyright 2026 by Randy Fellmy <https://www.coises.com/>.

// The source code contained in this file is independent of Notepad++ code.
// It is released under the MIT (Expat) license:
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and 
// associated documentation files (the "Software"), to deal in the Software without restriction, 
// including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, 
// and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, 
// subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in all copies or substantial 
// portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT 
// LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
// IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, 
// WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE 
// SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

#pragma once

#define NOMINMAX
#include <algorithm>
#include <array>
#include <format>
#include <mbstring.h>
#include <unicode/brkiter.h>
#include <unicode/bytestream.h>
#include <unicode/casemap.h>
#include <unicode/edits.h>
#include <unicode/normalizer2.h>
#include <unicode/ucnv.h>
#include <unicode/utf8.h>
#include <vector>
#include <windows.h>
#include "PlainTextSearch.h"
#include "Framework/UnicodeFormatTranslation.h"


namespace {

class CharacterLookupTable {
    std::array<bool, 256> lut{};
public:
    constexpr CharacterLookupTable(std::string_view chars) noexcept { for (unsigned char c : chars) lut[c] = true; }
    constexpr bool operator()(char c) const noexcept { return lut[static_cast<unsigned char>(c)]; }
    constexpr bool operator()(unsigned char c) const noexcept { return lut[c]; }
};

static constexpr CharacterLookupTable
    safeWord("\x00\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f"
             "\x10\x11\x12\x13\x14\x15\x16\x17\x18\x19\x1a\x1b\x1c\x1d\x1e\x1f"
             " !#$%&()*+-/;<=>?@[\\]^`{|}~\x7f");

bool composeEdits(icu::Edits& edits3, icu::Edits& edits1, icu::Edits& edits2) {
    if (edits1.hasChanges() && edits2.hasChanges()) {
        edits3.reset();
        UErrorCode ec = U_ZERO_ERROR;
        edits3.mergeAndAppend(edits1, edits2, ec);
        if (U_FAILURE(ec)) return false;
    }
    else if (edits1.hasChanges()) std::swap(edits3, edits1);
    else if (edits2.hasChanges()) std::swap(edits3, edits2);
    else edits3.reset();
    return true;
}

intptr_t nextNewLine(std::string_view s, unsigned int codepage, intptr_t p, intptr_t stop = 0) {
    if (s.empty()) return 0;
    if (codepage == 1200 || codepage == 1201) /* UTF-16 LE/BE */ {
        const intptr_t wp = (p + 1) / 2;
        if (wp <= 0) return 0;
        const intptr_t len = s.length();
        const intptr_t wlen = len / 2;
        const intptr_t wlim = stop <= 1 ? wlen : std::min(wlen, stop / 2);
        if (wp > wlim) return -1;
        if (wp == wlen) return len;
        const uint16_t lf = codepage == 1200 ? 0x000A : 0x0A00;
        const uint16_t cr = codepage == 1200 ? 0x000D : 0x0D00;
        const uint16_t* const w = reinterpret_cast<const uint16_t* const>(s.data());
        if (w[wp-1] == lf) return p;
        if (w[wp-1] == cr) return w[wp] == lf ? p + 2 : p;
        for (intptr_t i = wp; i < wlim; ++i) {
            if (w[i] == lf) return (i + 1) * 2;
            if (w[i] == cr) return (i + 1 < wlen && w[i + 1] == lf) ? (i + 2) * 2 : (i + 1) * 2;
        }
        return wlim == wlen ? len : -1;
    }
    if (p <= 0) return 0;
    const intptr_t len = s.length();
    const intptr_t lim = stop <= 0 ? len : std::min(len, stop);
    if (p > lim) return -1;
    if (p == len) return len;
    if (s[p-1] == '\n') return p;
    if (s[p-1] == '\r') return s[p] == '\n' ? p + 1 : p;
    for (intptr_t i = p; i < lim; ++i) {
        if (s[i] == '\n') return (i + 1);
        if (s[i] == '\r') return (i + 1 < len && s[i + 1] == '\n') ? i + 2 : i + 1;
    }
    return lim == len ? len : -1;
}

constexpr std::string_view foldNonDecomposingLatin(UChar32 cp) {
    switch (cp) {
    case 0x00C6: return "AE"; // Æ
    case 0x00D0: return "D";  // Ð
    case 0x00D8: return "O";  // Ø
    case 0x00DE: return "TH"; // Þ
    case 0x0110: return "D";  // Đ
    case 0x0126: return "H";  // Ħ
    case 0x0132: return "IJ"; // Ĳ
    case 0x0141: return "L";  // Ł
    case 0x0152: return "OE"; // Œ
    case 0x0166: return "T";  // Ŧ
    case 0x1E9E: return "SS"; // ẞ
    case 0x00DF: return "ss"; // ß
    case 0x00E6: return "ae"; // æ
    case 0x00F0: return "d";  // ð
    case 0x00F8: return "o";  // ø
    case 0x00FE: return "th"; // þ
    case 0x0111: return "d";  // đ
    case 0x0127: return "h";  // ħ
    case 0x0131: return "i";  // ı
    case 0x0133: return "ij"; // ĳ
    case 0x0138: return "k";  // ĸ
    case 0x0142: return "l";  // ł
    case 0x0153: return "oe"; // œ
    case 0x0167: return "t";  // ŧ
    default:     return "";
    }
}

struct Buffer {
    enum class Boundary { Unknown, Encoding, Normalization, Word, Line, Document };
    std::string text;
    icu::Edits edits;
    std::vector<int> linemap;
    intptr_t length    = 0;                  // length of source represented in this buffer
    intptr_t line      = 0;                  // line (counting from zero) in which the buffer starts
    intptr_t offset    = 0;                  // offset into the line at which this buffer starts (zero except for very long lines)
    intptr_t position  = 0;                  // byte position in the document or file at which this buffer starts
    Boundary beginning = Boundary::Unknown;  // type of boundary at the beginning of this buffer
    Boundary ending    = Boundary::Unknown;  // type of boundary at the end of this buffer
    int buf2doc(int p);                      // convert a buffer position to a document/file position
    int doc2buf(int p);                      // convert a document/file position to a buffer position
    void invalidate();                       // reset this buffer to an empty state / mark it as unusable
    bool verify(int p, int q);               // verify that p and q represent positions that match input character boundaries
};

int Buffer::buf2doc(int p) {
    if (!edits.hasChanges()) return p;
    if (p <= 0) return 0;
    if (static_cast<size_t>(p) >= text.length()) return static_cast<int>(length);
    auto it = edits.getCoarseIterator();
    UErrorCode ec = U_ZERO_ERROR;
    return it.sourceIndexFromDestinationIndex(p, ec);
}

int Buffer::doc2buf(int p) {
    if (!edits.hasChanges()) return p;
    if (p <= 0) return 0;
    if (p >= length) return static_cast<int>(text.length());
    auto it = edits.getCoarseIterator();
    UErrorCode ec = U_ZERO_ERROR;
    return it.destinationIndexFromSourceIndex(p, ec);
}

void Buffer::invalidate() {
    text.clear();
    edits.reset();
    linemap.clear();
    length = line = offset = position = 0;
    beginning = ending = Boundary::Unknown;
}

bool Buffer::verify(int p, int q) {
    if (!edits.hasChanges()) return true;
    UErrorCode status = U_ZERO_ERROR;
    icu::Edits::Iterator it = edits.getFineIterator();
    if (!it.findDestinationIndex(p, status) || U_FAILURE(status)) return false;
    if (it.hasChange() && it.destinationIndex() < p) return false;
    if (q == p || q == static_cast<int>(text.length())) return true;
    if (!it.findDestinationIndex(q, status) || U_FAILURE(status)) return false;
    if (it.hasChange() && it.destinationIndex() < q) return false;
    return true;
}

struct MapDBCS {
    bool lead[256];
    bool trail[256];
    void setup(unsigned int codepage) {
        if (!codepage) {
            for (int i = 0; i < 256; ++i) {
                lead[i] = _ismbblead(i);
                trail[i] = _ismbbtrail(i);
            }
        }
        else {
            _locale_t loc = _create_locale(LC_CTYPE, ("." + std::to_string(codepage)).data());
            for (int i = 0; i < 256; ++i) {
                lead[i] = _ismbblead_l(i, loc);
                trail[i] = _ismbbtrail_l(i, loc);
            }
            _free_locale(loc);
        }
    }
    bool canBeLead(char c) const { return lead[static_cast<unsigned char>(c)]; }
    bool canBeTrail(char c) const { return trail[static_cast<unsigned char>(c)]; }
};

struct Needle {
    std::string raw;
    std::string matching;
    int linebreaks = 0;
};

}


struct PlainTextSearch::State {

    Scintilla::ScintillaCall* scip = 0;
    intptr_t     end = 0;
    intptr_t     gap = 0;
    const char*  pt1 = 0;
    const char*  pt2 = 0;

    unsigned int codepage = 0;
    UConverter*  converter = 0;
    MapDBCS      mapDBCS;

    const icu::Normalizer2* norm = 0;

    uint64_t  maskNormBoundary[4] = { ~0ULL, ~0ULL, ~0ULL, ~0ULL };
    bool      allNormBoundary     = true;

    enum class EncodingType { None, UTF8, UTF16, SBCS, DBCS } encodingType = EncodingType::None;

    Buffer  buffer;
    Needle  needle;
    Options options;

    std::string work1, work2;             // these variables
    std::u16string work3;                 // avoid reallocation
    icu::Edits edits1, edits2, edits3;    // each time
    std::vector<int32_t> offsets1;        // a new buffer
    icu::BreakIterator* wordBreaker = 0;  // is processed
    UText* wordUText = 0;

    intptr_t matched_length   = 0;
    intptr_t matched_line     = 0;
    intptr_t matched_offset   = 0;
    intptr_t matched_position = 0;

    State() = default;
    State(const State& s) : needle(s.needle), mapDBCS(s.mapDBCS), norm(s.norm), options(s.options) {
        if (options.wholeWord) {
            UErrorCode ec = U_ZERO_ERROR;
            wordBreaker = icu::BreakIterator::createWordInstance(icu::Locale::getRoot(), ec);
        }
    }

    ~State() {
        ucnv_close(converter);
        utext_close(wordUText);
        delete wordBreaker;
    }

    unsigned char doc(intptr_t p) const { return p >= gap ? pt2[p] : pt1[p]; }

    void ensureValid(bool force = false) {
        if (scip && (force || (pt1 == 0 && pt2 == 0))) {
            end = scip->Length();
            gap = scip->GapPosition();
            pt1 = gap > 0 ? reinterpret_cast<const char*>(scip->RangePointer(0, gap)) : 0;
            pt2 = gap < end ? reinterpret_cast<const char*>(scip->RangePointer(gap, end - gap)) - gap : 0;
        }
    }

    uint16_t val(intptr_t p) const {
        if (codepage == 1200)
            return static_cast<uint16_t>(static_cast<unsigned char>(pt1[p]))
                | (static_cast<uint16_t>(static_cast<unsigned char>(pt1[p + 1])) << 8);
        if (codepage == 1201)
            return static_cast<uint16_t>(static_cast<unsigned char>(pt1[p + 1]))
                | (static_cast<uint16_t>(static_cast<unsigned char>(pt1[p])) << 8);
        return doc(p);
    }

    intptr_t alignCharBoundary(intptr_t p) const;
    bool     fillBuffer();
    bool     getBuffer(intptr_t from, intptr_t to, int highThreshold = 0x10000, int slop = 0x400);
    bool     getBufferBack(intptr_t from, intptr_t to, int highThreshold = 0x10000, int slop = 0x400);
    intptr_t getNextSplit(intptr_t target, intptr_t stop);
    intptr_t getPrevSplit(intptr_t target, intptr_t stop);
    bool     isNormBoundary(intptr_t p) const;
    intptr_t prevChar(intptr_t p) const;
    void     reset();
    bool     search(intptr_t from, intptr_t to, uint64_t timeout);
    bool     searchBack(intptr_t from, intptr_t to, uint64_t timeout);
    bool     setCodepageAndConverter(unsigned int cp);
    void     updateNormBoundary();

};


void PlainTextSearch::State::reset() {
        buffer.invalidate();
        end = gap = 0;
        pt1 = pt2 = 0;
        scip = 0;
        matched_length = matched_line = matched_offset= matched_position = 0;
}


bool PlainTextSearch::State::setCodepageAndConverter(unsigned int cp) {
    if (cp == CP_ACP || cp == CP_THREAD_ACP) cp = GetACP();
    if (converter) {
        if (cp == codepage) {
            ucnv_reset(converter);
            return true;
        }
        ucnv_close(converter);
    }
    codepage = cp;
    switch (codepage) {
    case 20127:
    case CP_UTF8:
        encodingType = EncodingType::UTF8;
        break;
    case 1200:
    case 1201:
        encodingType = EncodingType::UTF16;
        break;
    default:
    {
        CPINFO cpi;
        GetCPInfo(codepage, &cpi);
        if (cpi.MaxCharSize == 1) encodingType = EncodingType::SBCS;
        else {
            encodingType = EncodingType::DBCS;
            mapDBCS.setup(codepage);
        }
    }
    }
    UErrorCode ec = U_ZERO_ERROR;
    converter = ucnv_open(std::format("windows-{}", codepage).c_str(), &ec);
    if (U_FAILURE(ec)) {
        ec = U_ZERO_ERROR;
        converter = ucnv_open(std::format("cp{}", codepage).c_str(), &ec);
        if (U_FAILURE(ec)) {
            ec = U_ZERO_ERROR;
            converter = ucnv_open(std::format("ibm-{}", codepage).c_str(), &ec);
            if (U_FAILURE(ec)) {
                converter = 0;
                encodingType = EncodingType::None;
                return false;
            }
        }
    }
    updateNormBoundary();
    return true;
}


PlainTextSearch::PlainTextSearch() {}

PlainTextSearch::PlainTextSearch(Scintilla::ScintillaCall& sciCall) { setup(sciCall); }

PlainTextSearch::PlainTextSearch(std::string_view s, unsigned int codepage) { setup(s, codepage); }

PlainTextSearch::PlainTextSearch(const PlainTextSearch& pts) { if (pts.state) state = std::make_unique<State>(*pts.state); }

PlainTextSearch::~PlainTextSearch() {}

bool PlainTextSearch::can_search() const {
    if (!state) return false;
    if (state->needle.matching.empty()) return false;
    state->ensureValid();
    return state->end != 0;
}

void PlainTextSearch::invalidate(bool buffer) {
    if (state) {
        if (buffer) {
            state->buffer.invalidate();
            state->matched_length = state->matched_line = state->matched_offset = state->matched_position = 0;
        }
        if (state->scip) {
            state->end = state->gap = 0;
            state->pt1 = state->pt2 = 0;
        }
    }
}

intptr_t PlainTextSearch::length  () const { return state->matched_length  ; }
intptr_t PlainTextSearch::line    () const { return state->matched_line    ; }
intptr_t PlainTextSearch::offset  () const { return state->matched_offset  ; }
intptr_t PlainTextSearch::position() const { return state->matched_position; }

bool PlainTextSearch::search(int timeout) {
    if (can_search()) {
        uint64_t timeBreak = timeout > 0 ? GetTickCount64() + timeout : 0;
        intptr_t from = state->matched_position + state->matched_length;
        if (state->getBuffer(from, state->end)) return state->search(from, state->end, timeBreak);
    }
    state->matched_length   = 0;
    state->matched_line     = 0;
    state->matched_offset   = 0;
    state->matched_position = 0;
    return false;
}

bool PlainTextSearch::search(intptr_t from, intptr_t to, int timeout) {
    if (can_search() && state->scip) {
        uint64_t timeBreak = timeout > 0 ? GetTickCount64() + timeout : 0;
        if (from < to) if (state->getBuffer(from, to)) return state->search(from, to, timeBreak);
        if (from > to) if (state->getBufferBack(from, to)) return state->searchBack(from, to, timeBreak);
    }
    state->matched_length   = 0;
    state->matched_line     = 0;
    state->matched_offset   = 0;
    state->matched_position = 0;
    return false;
}

bool PlainTextSearch::setup(Scintilla::ScintillaCall& sciCall) {
    if (state) state->reset();
    else state = std::make_unique<State>();
    state->scip = &sciCall;
    return state->setCodepageAndConverter(sciCall.CodePage());
}

bool PlainTextSearch::setup(std::string_view s, unsigned int codepage) {
    if (state) state->reset();
    else state = std::make_unique<State>();
    state->pt1 = state->pt2 = s.data();
    state->end = state->gap = (codepage == 1200 || codepage == 1201 ? s.length() & ~size_t(1) : s.length());
    return state->setCodepageAndConverter(codepage);
}


bool PlainTextSearch::find(const std::string& s, const Options& options) {

    if (state) invalidate();
    else state = std::make_unique<State>();
    if (s.empty()) return false;

    Needle& needle = state->needle;
    needle.raw = s;
    needle.linebreaks = 0;
    state->options = options;

    if (options.compatibility) {
        UErrorCode ec = U_ZERO_ERROR;
        state->norm = options.ignoreMarks ? icu::Normalizer2::getNFKDInstance(ec) 
                    : options.ignoreCase  ? icu::Normalizer2::getNFKCCasefoldInstance(ec)
                                          : icu::Normalizer2::getNFKCInstance(ec);
    }
    else {
        UErrorCode ec = U_ZERO_ERROR;
        state->norm = options.ignoreMarks ? icu::Normalizer2::getNFDInstance(ec) : icu::Normalizer2::getNFCInstance(ec);
    }

    state->updateNormBoundary();
    if (options.wholeWord && !state->wordBreaker) {
        UErrorCode ec = U_ZERO_ERROR;
        state->wordBreaker = icu::BreakIterator::createWordInstance(icu::Locale::getRoot(), ec);
    }

    std::string step1;
    {
        icu::StringByteSink<std::string> sink(&step1);
        UErrorCode ec = U_ZERO_ERROR;
        state->norm->normalizeUTF8(0, icu::StringPiece(needle.raw.data(), static_cast<int32_t>(needle.raw.length())), sink, 0, ec);
    }

    std::string step2;
    if (options.ignoreCase && (!options.compatibility || options.ignoreMarks)) {
        icu::StringByteSink<std::string> sink(&step2);
        UErrorCode ec = U_ZERO_ERROR;
        icu::CaseMap::utf8Fold(0, icu::StringPiece(step1.data(), static_cast<int32_t>(step1.length())), sink, 0, ec);
    }
    else step2 = std::move(step1);

    std::string step3;
    for (size_t i = 0; i < step2.length();) {
        if ((options.ignoreMarks || options.compatibility) && (step2[i] & 0x80)) {
            size_t j = i;
            UChar32 u;
            U8_NEXT(step2.data(), i, step2.length(), u);
            if (options.ignoreMarks && (U_GET_GC_MASK(u) & U_GC_M_MASK)) continue;
            if (options.compatibility) {
                std::string_view v = foldNonDecomposingLatin(u);
                if (!v.empty()) {
                    step3 += v;
                    continue;
                }
            }
            step3 += step2.substr(j, i - j);
        }
        else if (step2[i] == '\r') {
            if (++i == step2.length() || step2[i] != '\n') {
                step3 += '\n';
                ++needle.linebreaks;
            }
            continue;
        }
        else if (step2[i] == '\n') ++needle.linebreaks;
        step3 += step2[i++];
    }

    needle.matching = std::move(step3);
    return !needle.matching.empty();

}


// align an arbitrary byte offset to a valid character encoding boundary (middle of character goes to next valid boundary)

intptr_t PlainTextSearch::State::alignCharBoundary(intptr_t p) const {

    if (p <= 0) return 0;
    if (p >= end) return end;

    switch (encodingType) {

    case EncodingType::UTF8:
        for (;;) {
            if ((doc(p) & 0xC0) != 0x80) return p;
            if (++p == end) return p;
        }

    case EncodingType::UTF16:
        if (p & 1) ++p;
        if (p + 2 > end) return end;
        if (U16_IS_TRAIL(val(p)) && U16_IS_LEAD(val(p - 2))) return p + 2;
        return p;

    case EncodingType::DBCS:
        // To synchronize, go backward to find a byte that cannot be a lead byte. Following that point are
        // either valid pairs, or pairs of a lead byte and an invalid trail byte. If the string of bytes
        // preceding p that could be lead bytes is even in length, p is a valid character position;
        // if odd, either p points to a trail byte or an error byte (invalid trail byte).
        if (mapDBCS.canBeTrail(doc(p))) {
            intptr_t q = p;
            while (q > buffer.position && mapDBCS.canBeLead(doc(q - 1))) --q;
            return ((p - q) & 1) ? p + 1 : p;
        }
        return p;

    }

    return p;

}


// back up one character

intptr_t PlainTextSearch::State::prevChar(intptr_t p) const {

    if (p <= 0) return 0;
    if (p > end) p = end;

    switch (encodingType) {

    case EncodingType::UTF8:
        --p;
        while (p > 0 && (doc(p) & 0xC0) == 0x80) --p;
        return p;

    case EncodingType::UTF16:
        if (p & 1) return p & ~intptr_t(1);
        p -= 2;
        if (p >= 2 && U16_IS_TRAIL(val(p)) && U16_IS_LEAD(val(p - 2))) p -= 2;
        return p;

    case EncodingType::DBCS:
        // If the byte immediately before p cannot be a trail byte, it is a 1-byte character.
        // Otherwise, count consecutive potential lead bytes before p - 1:
        // an odd count means (p - 1) is the trail byte of a 2-byte character;
        // an even count means (p - 1) is a standalone 1-byte character.
        --p;
        if (p > 0 && mapDBCS.canBeTrail(doc(p))) {
            intptr_t q = p;
            while (q > buffer.position && mapDBCS.canBeLead(doc(q - 1))) --q;
            if ((p - q) & 1) --p;
        }
        return p;

    default: // SBCS
        return p - 1;

    }

}


// determine whether a character in a document or a file is a normalization boundary

bool PlainTextSearch::State::isNormBoundary(intptr_t p) const {
    if (p <= 0 || p >= end) return true;
    if (codepage == CP_UTF8) {
        unsigned char c = doc(p);
        int n = static_cast<int>(utf8byte::implicit_length(c));
        if (n < 2 || p + n > end) return true;
        UChar32 cp = n == 2 ? utf8byte::to32(c, doc(p + 1))
                   : n == 3 ? utf8byte::to32(c, doc(p + 1), doc(p + 2))
                            : utf8byte::to32(c, doc(p + 1), doc(p + 2), doc(p + 3));
        if (U_GET_GC_MASK(cp) & U_GC_M_MASK) return false;
        return !norm || norm->hasBoundaryBefore(cp);
    }
    if (encodingType == EncodingType::UTF16) {
        UChar32 cp = val(p);
        if (U16_IS_LEAD(cp) && p + 2 < end) {
            uint16_t trail = val(p + 2);
            if (U16_IS_TRAIL(trail)) cp = U16_GET_SUPPLEMENTARY(cp, trail);
        }
        if (U_GET_GC_MASK(cp) & U_GC_M_MASK) return false;
        return !norm || norm->hasBoundaryBefore(cp);
    }
    if (encodingType == EncodingType::SBCS) {
        if (allNormBoundary) return true;
        unsigned char b = doc(p);
        return (maskNormBoundary[b >> 6] >> (b & 63)) & 1ULL;
    }
    if (codepage == 932 && options.compatibility) {
        unsigned char b = doc(p);
        if (b == 0xDE || b == 0xDF) {
            intptr_t q = p;
            while (q > 0 && mapDBCS.canBeLead(doc(q - 1))) --q;
            if (((p - q) & 1) == 0) return false; // standalone halfwidth kana voiced/semi-voiced mark
        }
    }
    return true;
}

void PlainTextSearch::State::updateNormBoundary() {
    std::fill(std::begin(maskNormBoundary), std::end(maskNormBoundary), ~0ULL);
    allNormBoundary = true;
    if (!converter || !norm || encodingType != EncodingType::SBCS) return;
    for (int b = 0x80; b < 0x100; ++b) { 
        char src = static_cast<char>(b);
        const char* srcPtr = &src;
        UChar dst[8];
        UChar* dstPtr = dst;
        UErrorCode ec = U_ZERO_ERROR;
        ucnv_reset(converter);
        ucnv_toUnicode(converter, &dstPtr, dst + 8, &srcPtr, srcPtr + 1, nullptr, TRUE, &ec);
        if (U_FAILURE(ec) || dstPtr == dst) continue;
        UChar32 cp;
        int32_t i = 0;
        int32_t len = static_cast<int32_t>(dstPtr - dst);
        U16_NEXT(dst, i, len, cp);
        if ((U_GET_GC_MASK(cp) & U_GC_M_MASK) || (!norm->hasBoundaryBefore(cp))) {
            maskNormBoundary[b >> 6] &= ~(1ULL << (b & 63));
            allNormBoundary = false;
        }
    }
    ucnv_reset(converter);
}


// Finds a word-safe or normalization-safe split point in the document or file
// that will correspond to the end of the buffer under construction.
// This should be called only after an attempt to find a suitable line break split has failed.
// If no normalization-safe boundary can be found within 1 MiB of target, returns -1.
// If a boundary is found, sets buffer.ending as appropriate.

intptr_t PlainTextSearch::State::getNextSplit(intptr_t target, intptr_t stop) {

    if (stop <= 0 || stop >= end) /* Line ending search should have covered this, but just in case, check it again. */ {
        buffer.ending = Buffer::Boundary::Document;
        return end;  
    }

    target = alignCharBoundary(target);
    if (target >= end) {
        buffer.ending = Buffer::Boundary::Document;
        return end;  
    }

    if (encodingType == EncodingType::UTF16) {
        if (target > 1 && target + 2 <= end && val(target) == L'\n' && val(target - 2) == L'\r') {
            buffer.ending = Buffer::Boundary::Line;
            return target + 2;
        }
        for (intptr_t p = target; p <= stop - 2; p += 2) {
            uint16_t u = val(p);
            if (u < 0x80 && safeWord(static_cast<unsigned char>(u))) {
                buffer.ending = Buffer::Boundary::Word;
                return p;
            }
        }
    }
    else {
        if (target > 0 && doc(target) == '\n' && doc(target - 1) == '\r') {
            buffer.ending = Buffer::Boundary::Line;
            return target + 1;
        }
        if (encodingType == EncodingType::DBCS) {
            for (intptr_t p = target; p < stop; ++p) {
                unsigned char c = doc(p);
                if (c < 0x40 && safeWord(c)) {
                    buffer.ending = Buffer::Boundary::Word;
                    return p;
                }
            }
        }
        else {
            for (intptr_t p = target; p < stop; ++p) if (safeWord(doc(p))) {
                buffer.ending = Buffer::Boundary::Word;
                return p;
            }
        }
    }

    const intptr_t hardStop = std::min<intptr_t>(end, target + 0x100000);
    for (intptr_t p = target; p < hardStop; p = alignCharBoundary(p + 1)) if (isNormBoundary(p)) {
        buffer.ending = Buffer::Boundary::Normalization;
        return p;
    }

    if (hardStop == end) {
        buffer.ending = Buffer::Boundary::Document;
        return end;
    }
    return -1;

}

// getPrevSplit is similar to getNextSplit. It must not be called if UTF-16 encoding is possible.

intptr_t PlainTextSearch::State::getPrevSplit(intptr_t target, intptr_t stop) {

    if (stop <= 0 || stop >= end || target <= 0) /* Line ending search should have covered this, but just in case, check it again. */ {
        buffer.beginning = Buffer::Boundary::Document;
        return 0;  
    }

    target = prevChar(target + 1);
    if (target <= 0) {
        buffer.beginning = Buffer::Boundary::Document;
        return 0;  
    }

    if (target > 0 && doc(target) == '\n' && doc(target - 1) == '\r') {
        buffer.beginning = Buffer::Boundary::Word;  // Boundary::Line is only used when the break is after a line ending
        return target - 1;
    }

    if (encodingType == EncodingType::DBCS) {
        for (intptr_t p = target; p > stop; --p) {
            unsigned char c = doc(p);
            if (c < 0x40 && safeWord(c)) {
                buffer.beginning = Buffer::Boundary::Word;
                return p;
            }
        }
    }
    else {
        for (intptr_t p = target; p > stop; --p) if (safeWord(doc(p))) {
            buffer.beginning = Buffer::Boundary::Word;
            return p;
        }
    }

    const intptr_t hardStop = std::max<intptr_t>(0, target - 0x100000);
    for (intptr_t p = target; p > hardStop; p = prevChar(p)) if (isNormBoundary(p)) {
        buffer.beginning = Buffer::Boundary::Normalization;
        return p;
    }

    if (hardStop == 0) {
        buffer.beginning = Buffer::Boundary::Document;
        return 0;
    }
    return -1;

}



// getBuffer makes a buffer available for searching by taking a range of characters
// from the source document or file, converting it to UTF-8 and normalizing it as
// required by the search options.
// 
// from: the first position in the document or file to be searched
// 
// to: one past the last position in the document or file expected to be useful
// 
// continuation: true if there is no need to validate the "from" position
// as a suitable place to start a buffer
// 
// highThreshold (default 64 KiB): approximate maximum buffer size
// 
// slop (default 1 KiB): maximum beyond highThreshold to look for an ideal split point
//
// When getBuffer returns true, the buffer contains the "from" position and at least
// enough converted and normalized text to extend as far as the "from" position plus
// the length of needle.matching (the normalized search text).
// 
// If the existing buffer satisfies those conditions, getBuffer returns true
// without fetching a new buffer.
// 
// getBuffer returns false if:
// 
// * the conditions for a true return cannot be satisfied (for example, the result
//   of converting all the text in the document or file following the "from" position
//   is shorter than the length of needle.matching, or the "from" position is not
//   within the document or file).
// 
// * the result of converting and normalizing the text between the "from" position
//   and the smaller of the "to" position or the end of the document or file is shorter
//   than the length of needle.matching.
// 
// * internal "sanity check" limits are exceeded. This can happen if the document or file
//   is malformed according to the rules of its encoding, is a binary file (not text), or
//   is intentionally constructed in an abnormal way that would not be found in a useful
//   text file (such as containing one million Unicode combining characters in a row).
// 
// * the source is a file (not a Scintilla document) and getBuffer is called with "from"
//   non-zero and not within or at the end of the existing buffer. 
// 
// When getBuffer fetches a new buffer and options.wholeWord is true, getBuffer assures
// that there are sufficient characters in the buffer before the "from" position to avoid
// a false positive word boundary check at or after the "from" position.
// 
// getBuffer breaks after a line break if possible, but if the length of a line exceeds
// highThreshold then getBuffer will seek a safe split point within the long line. A buffer
// that does not begin at a line break can be recognized by buffer.offset not being zero;
// the type of ending is stored in buffer.ending.


bool PlainTextSearch::State::getBuffer(intptr_t from, intptr_t to, int highThreshold, int slop) {

    if (from < 0 || to <= from) return false;
    if (!scip && from != 0 && (from < buffer.position || from > buffer.position + buffer.length)) return false;
    ensureValid();
    if (from >= end) return false;

    // Find origin (first position in new buffer) to be sure it is on a normalization boundary.
    // If options.whole word is true, be sure either it is a word boundary or it falls enough
    // characters before the from position to avoid a false positive for a word boundary.

    intptr_t origin = from;
    if (from > 0 && !(from == buffer.position + buffer.length && (!options.wholeWord || buffer.ending >= Buffer::Boundary::Word))) {
        intptr_t backstop = (!scip && from >= buffer.position && from <= buffer.position + buffer.length) ? buffer.position : 0;
        if (options.wholeWord) origin = prevChar(prevChar(from));
        while (origin > backstop && !isNormBoundary(origin)) origin = prevChar(origin);
    }

    // Determine whether the existing buffer satisfies the request; no buffer can satisfy
    // the request; or a new buffer is to be fetched.

    if (origin >= buffer.position && from < buffer.position + buffer.length) {
        bool containsTo = to <= buffer.position + buffer.length;
        intptr_t matchable = containsTo ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : buffer.text.length();
        matchable -= buffer.doc2buf(static_cast<int>(from - buffer.position));
        if (matchable >= static_cast<intptr_t>(needle.matching.length())) return true;
        if (containsTo || buffer.position + buffer.length == end) return false;
    }

    // Find the new values that will be assigned to buffer.line and buffer.offset
    // before modifying the existing buffer.

    intptr_t newLine = 0;
    intptr_t newOffset = 0;
    buffer.beginning = origin == 0                               ? Buffer::Boundary::Document
                     : origin == buffer.position + buffer.length ? buffer.beginning = buffer.ending
                                                                 : Buffer::Boundary::Unknown;
    if (origin > 0) {
        if (scip) {
            newLine = scip->LineFromPosition(origin);
            newOffset = origin - scip->PositionFromLine(buffer.line);
            ensureValid(true);
        }
        else {
            if (origin == buffer.position + buffer.length) /* next buffer */ {
                if (buffer.linemap.size() > 1) {
                    newLine = buffer.line + buffer.linemap.size() - 1;
                    newOffset = buffer.ending >= Buffer::Boundary::Line ? 0 : buffer.length - buffer.buf2doc(buffer.linemap.back());
                }
                else {
                    newLine = buffer.line;
                    newOffset = buffer.offset + buffer.length;
                }
            }
            else /* overlapping buffer */ {
                auto it = std::ranges::upper_bound(buffer.linemap, buffer.doc2buf(static_cast<int>(origin - buffer.position))) - 1;
                ptrdiff_t skip = std::distance(buffer.linemap.begin(), it);
                if (skip) {
                    newLine = buffer.line + skip;
                    newOffset = origin - buffer.position - buffer.buf2doc(*it);
                }
                else {
                    newLine = buffer.line;
                    newOffset = buffer.offset + origin - buffer.position;
                }
            }
        }
    }

    for (intptr_t targetBufferEnd = from + 16 + (encodingType == EncodingType::UTF16 ? 3 : 2) * needle.matching.length()
        ;;targetBufferEnd += std::max<intptr_t>(buffer.length, highThreshold)) {

        // Choose the buffer length. This is in a loop because while it is unlikely, it is possible
        // for the first attempt to yield fewer characters than needle.matching.length().

        intptr_t target = std::min(to, std::max(targetBufferEnd, from + highThreshold));
        buffer.line = newLine;
        buffer.offset = newOffset;
        buffer.position = origin;
        if (target + slop >= end) {
            buffer.length = end - origin;
            buffer.ending = Buffer::Boundary::Document;
        }
        else {
            intptr_t stop = std::max(origin + highThreshold, target + slop);
            intptr_t p;
            if (scip) {
                p = scip->PositionFromLine(scip->LineFromPosition(target) + 1);
                ensureValid(true);
                if (p > stop) p = -1;
            }
            else p = nextNewLine(std::string_view(pt1, end), codepage, target, stop);
            if (p > origin) buffer.ending = Buffer::Boundary::Line;
            else {
                p = getNextSplit(target, stop);  // NB: getNextSplit sets buffer.ending
                if (p < 0) /* something went very wrong; we can't continue */ {
                    buffer.invalidate();
                    return false;
                }
            }
            buffer.length = p - origin;
        }
        
        if (!fillBuffer()) /* something went very wrong; we can't continue */ {
            buffer.invalidate();
            return false;
        }

        bool containsTo = to <= buffer.position + buffer.length;
        intptr_t matchable = containsTo ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : buffer.text.length();
        matchable -= buffer.doc2buf(static_cast<int>(from - buffer.position));
        if (matchable >= static_cast<intptr_t>(needle.matching.length())) break;
        if (containsTo || buffer.position + buffer.length == end) {
            buffer.invalidate();
            return false;
        }

        // buffer.text is required to contain at least as much text following
        // the position corresponding to "from" as the length of needle.matching.
        // Usually either that will be the case or there won't be enough text before
        // "to" or the end of the document or file to match, in which case control
        // will not reach this point.

        // In the rare case in which control does reach this point, the buffer size
        // was limited by std::max(targetBufferEnd, from + highThreshold) but
        // normalization "collapsed" the source text so far that no match is
        // possible. In that case we raise targetBufferEnd and try again. Eventually
        // either enough text will be found, or "to" or the end of the document will
        // become the limiting factor and getBuffer will return false.

    }

    if (options.wholeWord && wordBreaker) {
        UErrorCode ec = U_ZERO_ERROR;
        wordUText = utext_openUTF8(wordUText, buffer.text.data(), static_cast<int64_t>(buffer.text.length()), &ec);
        if (U_SUCCESS(ec)) wordBreaker->setText(wordUText, ec);
    }

    return true;

}


bool PlainTextSearch::State::getBufferBack(intptr_t from, intptr_t to, int highThreshold, int slop) {

    ensureValid();
    if (from <= 0 || from > end || to >= from || !scip) return false;

    // Find origin (last position in new buffer) to be sure it is on a normalization boundary.
    // If options.whole word is true, be sure either it is a word boundary or it falls enough
    // characters after the from position to avoid a false positive for a word boundary.
    // 
    // FIX: The following process for finding a "safe" origin seems inefficient and maybe inaccurate.
    // How to handle the situation where there is a long span without a safe word break?
    // When searching forward, we take two characters before from as enough to avoid a false positive
    // word break, but does a similar formula work for characters after, when searching backward?
    // We have to be careful that anything that uses doc() isn't guaranteed (at least, according to
    // documentation) to work after any Scintilla command without an intervening ensureValid(true).

    intptr_t origin = scip->PositionAfter(from - 1);
    if (options.wholeWord) {
        while (origin < end && !safeWord(scip->CharacterAt(origin))) origin = scip->PositionAfter(origin);
        ensureValid(true);
    }
    else {
        ensureValid(true);
        while (origin < end && !isNormBoundary(origin)) {
            origin = scip->PositionAfter(origin);
            ensureValid(true);
        }
    }

    // Determine whether the existing buffer satisfies the request; no buffer can satisfy
    // the request; or a new buffer is to be fetched.

    if (origin <= buffer.position + buffer.length && from > buffer.position) {
        bool containsTo = to >= buffer.position;
        intptr_t matchable = buffer.doc2buf(static_cast<int>(from - buffer.position));
        if (containsTo) matchable -= buffer.doc2buf(static_cast<int>(to - buffer.position));
        if (matchable >= static_cast<intptr_t>(needle.matching.length())) return true;
        if (containsTo || !buffer.position) return false;
    }

    buffer.ending = origin == end             ? Buffer::Boundary::Document
                  : origin == buffer.position ? buffer.ending = buffer.beginning
                                              : Buffer::Boundary::Unknown;

    for (intptr_t targetBufferStart = from - 16 - 2 * needle.matching.length()
        ;;targetBufferStart -= std::max<intptr_t>(buffer.length, highThreshold)) {

        // Choose the buffer length. This is in a loop because while it is unlikely, it is possible
        // for the first attempt to yield fewer characters than needle.matching.length().

        intptr_t target = std::max(to, std::min(targetBufferStart, from - highThreshold));
        if (target - slop <= 0) {
            buffer.beginning = Buffer::Boundary::Document;
            buffer.length = origin;
            buffer.line = buffer.offset = buffer.position = 0;
        }
        else {
            intptr_t stop = std::min(origin - highThreshold, target - slop);
            intptr_t p = scip->PositionFromLine(scip->LineFromPosition(target));
            ensureValid(true);
            if (p >= stop) buffer.beginning = Buffer::Boundary::Line;
            else {
                p = getPrevSplit(target, stop);  // NB: getPrevSplit sets buffer.beginning
                if (p < 0) /* something went very wrong; we can't continue */ {
                    buffer.invalidate();
                    return false;
                }
            }
            buffer.length = origin - p;
            buffer.line = scip->LineFromPosition(p);
            buffer.offset = p - scip->PositionFromLine(buffer.line);
            buffer.position = p;
        }
        
        if (!fillBuffer()) /* something went very wrong; we can't continue */ {
            buffer.invalidate();
            return false;
        }

        bool containsTo = to >= buffer.position;
        intptr_t matchable = buffer.doc2buf(static_cast<int>(from - buffer.position));
        if (containsTo) matchable -= buffer.doc2buf(static_cast<int>(to - buffer.position));
        if (matchable >= static_cast<intptr_t>(needle.matching.length())) break;
        if (containsTo || !buffer.position) {
            buffer.invalidate();
            return false;
        }

        // buffer.text is required to contain at least as much text preceding
        // the position corresponding to "from" as the length of needle.matching.
        // Usually either that will be the case or there won't be enough text following
        // "to" or the beginning of the document or file to match, in which case control
        // will not reach this point.

        // In the rare case in which control does reach this point, the buffer size
        // was limited by std::min(targetBufferStart, from - highThreshold) but
        // normalization "collapsed" the source text so far that no match is
        // possible. In that case we reduce targetBufferStart and try again. Eventually
        // either enough text will be found, or "to" or the beginning of the document will
        // become the limiting factor and getBuffer will return false.

    }

    if (options.wholeWord && wordBreaker) {
        UErrorCode ec = U_ZERO_ERROR;
        wordUText = utext_openUTF8(wordUText, buffer.text.data(), static_cast<int64_t>(buffer.text.length()), &ec);
        if (U_SUCCESS(ec)) wordBreaker->setText(wordUText, ec);
    }

    return true;

}


bool PlainTextSearch::State::fillBuffer() {

    intptr_t bufferEnd = buffer.position + buffer.length;
    edits1.reset();

    if (encodingType == EncodingType::UTF8) {

        if (bufferEnd <= gap) work1.assign(pt1 + buffer.position, buffer.length);
        else if (buffer.position >= gap) work1.assign(pt2 + buffer.position, buffer.length);
        else {
            work1.reserve(buffer.length);
            work1.assign(pt1 + buffer.position, gap - buffer.position);
            work1.append(pt2 + gap, bufferEnd - gap);
        }
        edits1.addUnchanged(static_cast<int>(buffer.length));

    }

    else if (encodingType == EncodingType::UTF16) {
        return false;  // FIX: Doesn't make sense to process this as a legacy encoding. Note: this can never be a split buffer.
    }

    else /* legacy codepage */ {

        // TO DO: This is inefficient for the common case when most characters are ASCII. Redesign needed.

        work1.clear();
        work3.resize(buffer.length * 2 + 4);
        offsets1.resize(work3.length());
        int offsetBreakIndex = 0;
        int offsetBreakValue = 0;
        UChar* ptr3 = work3.data();
        UErrorCode ec = U_ZERO_ERROR;
        ucnv_reset(converter);
        if (buffer.position < gap) {
            const char* p = pt1 + buffer.position;
            ucnv_toUnicode(converter, &ptr3, work3.data() + work3.length(), &p,
                           pt1 + std::min(buffer.position + buffer.length, gap),
                           offsets1.data(), buffer.position + buffer.length <= gap, &ec);
        }
        if (buffer.position + buffer.length > gap) {
            const char* p = pt2 + std::max(buffer.position, gap);
            if (buffer.position < gap) {
                offsetBreakIndex = static_cast<int>(ptr3 - work3.data());
                offsetBreakValue = static_cast<int>(gap - buffer.position);
            }
            ucnv_toUnicode(converter, &ptr3, work3.data() + work3.length(), &p,
                           pt2 + buffer.position + buffer.length,
                           offsets1.data() + (offsetBreakIndex), true, &ec);
        }
        if (U_FAILURE(ec)) return false;
        work3.resize(ptr3 - work3.data());
        int len3 = static_cast<int>(work3.length());

        int sourceOffset = 0;
        for (int i = 0; i < len3;) {
            int char_src_off = i < offsetBreakIndex || offsets1[i] < 0 ? offsets1[i] : offsets1[i] + offsetBreakValue;
            UChar32 cp;
            U16_NEXT(work3.data(), i, len3, cp);
            int i_src_off = i < offsetBreakIndex || offsets1[i] < 0 ? offsets1[i] : offsets1[i] + offsetBreakValue;
            char utf8Char[4];
            int utf8CharLen = 0;
            UBool is_error = FALSE;
            U8_APPEND(utf8Char, utf8CharLen, 4, cp, is_error);
            work1.append(utf8Char, utf8CharLen);
            while (i < len3 && (i_src_off == -1 || i_src_off == char_src_off)) /* legacy char -> multiple Unicode code points */ {
                U16_NEXT(work3.data(), i, len3, cp);
                i_src_off = i < offsetBreakIndex || offsets1[i] < 0 ? offsets1[i] : offsets1[i] + offsetBreakValue;
                int extra = 0;
                U8_APPEND(utf8Char, extra, 4, cp, is_error);
                work1.append(utf8Char, extra);
                utf8CharLen += extra;
            }
            int nextOffset = (i < len3) ? i_src_off : static_cast<int>(buffer.length);
            if (nextOffset < sourceOffset) nextOffset = sourceOffset;
            int src_bytes = nextOffset - sourceOffset;
            sourceOffset = nextOffset;
            if (src_bytes == 1 && utf8CharLen == 1) edits1.addUnchanged(1);
            else edits1.addReplace(src_bytes, utf8CharLen);
        }

        if (sourceOffset < buffer.length) edits1.addReplace(static_cast<int>(buffer.length) - sourceOffset, 0);

    }

    work2.clear();
    edits2.reset();
    {
        icu::StringByteSink<std::string> sink(&work2);
        UErrorCode ec = U_ZERO_ERROR;
        norm->normalizeUTF8(0, icu::StringPiece(work1.data(), static_cast<int32_t>(work1.length())), sink, &edits2, ec);
    }

    composeEdits(edits3, edits1, edits2);

    work1.clear();
    edits1.reset();
    if (options.ignoreCase && (!options.compatibility || options.ignoreMarks)) {
        icu::StringByteSink<std::string> sink(&work1);
        UErrorCode ec = U_ZERO_ERROR;
        icu::CaseMap::utf8Fold(0, icu::StringPiece(work2.data(), static_cast<int32_t>(work2.length())), sink, &edits1, ec);
    }
    else work1.swap(work2);

    composeEdits(edits2, edits3, edits1);

    buffer.text.clear();
    buffer.text.reserve(work1.size());
    edits1.reset();
    buffer.linemap = {0};

    for (int i = 0; i < static_cast<int>(work1.length());) {
        if ((options.ignoreMarks || options.compatibility) && (work1[i] & 0x80)) {
            int j = i;
            UChar32 u;
            U8_NEXT(work1.data(), i, static_cast<int>(work1.length()), u);
            if (options.ignoreMarks && (U_GET_GC_MASK(u) & U_GC_M_MASK)) {
                edits1.addReplace(i - j, 0);
                continue;
            }
            if (options.compatibility) {
                std::string_view v = foldNonDecomposingLatin(u);
                if (!v.empty()) {
                    buffer.text += v;
                    edits1.addReplace(i - j, static_cast<int>(v.length()));
                    continue;
                }
            }
            buffer.text += work1.substr(j, i - j);
            edits1.addUnchanged(i - j);
            continue;
        }
        if (work1[i] == '\r') {
            if (++i == static_cast<int>(work1.length()) || work1[i] != '\n') {
                buffer.text += '\n';
                edits1.addReplace(1, 1);
                buffer.linemap.push_back(static_cast<int>(buffer.text.length()));
            }
            else edits1.addReplace(1, 0);
            continue;
        }
        if (work1[i] == '\n') buffer.linemap.push_back(static_cast<int>(buffer.text.length() + 1));
        buffer.text += work1[i++];
        edits1.addUnchanged(1);
    }

    composeEdits(buffer.edits, edits2, edits1);

    return true;

}


bool PlainTextSearch::State::search(intptr_t from, intptr_t to, uint64_t timeout) {

    if (from >= buffer.position && from < buffer.position + buffer.length && to > buffer.position) {

        for (intptr_t docPosition = from;;) {

            size_t bufferTo = to - buffer.position < buffer.length
                            ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : buffer.text.length();
            std::string_view text = std::string_view(buffer.text).substr(0, bufferTo);
            bool docPositionAlreadyAdvanced = false;
        
            for (size_t p = buffer.doc2buf(static_cast<int>(docPosition - buffer.position));
                 (p = text.find(needle.matching, p)) != std::string::npos;) {
        
                int q = static_cast<int>(p + needle.matching.length());
                int r = static_cast<int>(p);

                if (!buffer.verify(r, q)) {
                    UChar32 u;
                    U8_NEXT(buffer.text.data(), r, static_cast<int>(buffer.text.length()), u);
                    p = r;
                    continue;
                }
        
                if (!options.ignoreMarks && q < static_cast<int>(buffer.text.length())) {
                    UChar32 u;
                    U8_NEXT(buffer.text.data(), r, static_cast<int>(buffer.text.length()), u);
                    if (U_GET_GC_MASK(u) & U_GC_M_MASK) {
                        p = r;
                        continue;
                    }
                }
        
                if (options.wholeWord) {
                    if ( (p != 0 && !safeWord(buffer.text[p - 1]) && !wordBreaker->isBoundary(r))
                      || (q != static_cast<int>(buffer.text.length()) && !safeWord(buffer.text[q]) && !wordBreaker->isBoundary(q)) ) {
                        UChar32 u;
                        U8_NEXT(buffer.text.data(), r, static_cast<int>(buffer.text.length()), u);
                        p = r;
                        continue;
                    }
                    if (buffer.ending < Buffer::Boundary::Word && buffer.position + buffer.length < end) {
                        int trailingBaseChars = 0;
                        for (int t = q; t < static_cast<int>(buffer.text.length()) && trailingBaseChars < 2;) {
                            UChar32 u;
                            U8_NEXT(buffer.text.data(), t, static_cast<int>(buffer.text.length()), u);
                            if (!(U_GET_GC_MASK(u) & U_GC_M_MASK)) ++trailingBaseChars;
                        }
                        if (trailingBaseChars < 2) {
                            docPositionAlreadyAdvanced = true;
                            docPosition = buffer.position + buffer.buf2doc(r);
                            break;
                        }
                    }
                }

                int mp = buffer.buf2doc(r);
                matched_position = mp + buffer.position;
                matched_length = buffer.buf2doc(q) - mp;
                if (buffer.linemap.empty()) {
                    if (scip) {
                        matched_line = scip->LineFromPosition(matched_position);
                        matched_offset = matched_position - scip->PositionFromLine(matched_line);
                        ensureValid(true);
                    }
                    else matched_line = matched_offset = -1;
                }
                else {
                    auto it = std::ranges::upper_bound(buffer.linemap, static_cast<int>(p)) - 1;
                    matched_line = std::distance(buffer.linemap.begin(), it) + buffer.line;
                    matched_offset = mp - buffer.buf2doc(*it);
                }
                return true;
        
            }
        
            intptr_t bufferEnd = buffer.position + buffer.length;
            if (bufferEnd >= end || bufferEnd >= to) break;
        
            if (docPositionAlreadyAdvanced) {
                if (docPosition <= buffer.position) break;  // Pathological input... let it fail.
            }
            else docPosition = !needle.linebreaks && buffer.ending == Buffer::Boundary::Line ? bufferEnd
                : alignCharBoundary(1 + buffer.position
                                      + buffer.buf2doc(static_cast<int>(buffer.text.length() - needle.matching.length())));

            if (timeout && GetTickCount64() >= timeout) {
                matched_length   = 0;
                matched_line     = 0;
                matched_offset   = 0;
                matched_position = docPosition;
                return true;
            }
        
            if (!getBuffer(docPosition, to)) break;
        
        }

    }

    matched_length   = 0;
    matched_line     = 0;
    matched_offset   = 0;
    matched_position = 0;
    return false;

}


bool PlainTextSearch::State::searchBack(intptr_t from, intptr_t to, uint64_t timeout) {  // TODO: Not reversed yet

    if (from >= buffer.position && from < buffer.position + buffer.length && to > buffer.position) {

        for (intptr_t docPosition = from;;) {

            size_t bufferTo = to - buffer.position < buffer.length
                ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : buffer.text.length();
            std::string_view text = std::string_view(buffer.text).substr(0, bufferTo);
            bool docPositionAlreadyAdvanced = false;

            for (size_t p = buffer.doc2buf(static_cast<int>(docPosition - buffer.position));
                (p = text.find(needle.matching, p)) != std::string::npos;) {

                int q = static_cast<int>(p + needle.matching.length());
                int r = static_cast<int>(p);

                if (!buffer.verify(r, q)) {
                    UChar32 u;
                    U8_NEXT(buffer.text.data(), r, static_cast<int>(buffer.text.length()), u);
                    p = r;
                    continue;
                }

                if (!options.ignoreMarks && q < static_cast<int>(buffer.text.length())) {
                    UChar32 u;
                    U8_NEXT(buffer.text.data(), r, static_cast<int>(buffer.text.length()), u);
                    if (U_GET_GC_MASK(u) & U_GC_M_MASK) {
                        p = r;
                        continue;
                    }
                }

                if (options.wholeWord) {
                    if ( (p != 0 && !safeWord(buffer.text[p - 1]) && !wordBreaker->isBoundary(r))
                        || (q != static_cast<int>(buffer.text.length()) && !safeWord(buffer.text[q]) && !wordBreaker->isBoundary(q)) ) {
                        UChar32 u;
                        U8_NEXT(buffer.text.data(), r, static_cast<int>(buffer.text.length()), u);
                        p = r;
                        continue;
                    }
                    if (buffer.ending < Buffer::Boundary::Word && buffer.position + buffer.length < end) {
                        int trailingBaseChars = 0;
                        for (int t = q; t < static_cast<int>(buffer.text.length()) && trailingBaseChars < 2;) {
                            UChar32 u;
                            U8_NEXT(buffer.text.data(), t, static_cast<int>(buffer.text.length()), u);
                            if (!(U_GET_GC_MASK(u) & U_GC_M_MASK)) ++trailingBaseChars;
                        }
                        if (trailingBaseChars < 2) {
                            docPositionAlreadyAdvanced = true;
                            docPosition = buffer.position + buffer.buf2doc(r);
                            break;
                        }
                    }
                }

                int mp = buffer.buf2doc(r);
                matched_position = mp + buffer.position;
                matched_length = buffer.buf2doc(q) - mp;
                if (buffer.linemap.empty()) {
                    if (scip) {
                        matched_line = scip->LineFromPosition(matched_position);
                        matched_offset = matched_position - scip->PositionFromLine(matched_line);
                        ensureValid(true);
                    }
                    else matched_line = matched_offset = -1;
                }
                else {
                    auto it = std::ranges::upper_bound(buffer.linemap, static_cast<int>(p)) - 1;
                    matched_line = std::distance(buffer.linemap.begin(), it) + buffer.line;
                    matched_offset = mp - buffer.buf2doc(*it);
                }
                return true;

            }

            intptr_t bufferEnd = buffer.position + buffer.length;
            if (bufferEnd >= end || bufferEnd >= to) break;

            if (docPositionAlreadyAdvanced) {
                if (docPosition <= buffer.position) break;  // Pathological input... let it fail.
            }
            else docPosition = !needle.linebreaks && buffer.ending == Buffer::Boundary::Line ? bufferEnd
                : alignCharBoundary(1 + buffer.position
                    + buffer.buf2doc(static_cast<int>(buffer.text.length() - needle.matching.length())));

            if (timeout && GetTickCount64() >= timeout) {
                matched_length   = 0;
                matched_line     = 0;
                matched_offset   = 0;
                matched_position = docPosition;
                return true;
            }

            if (!getBuffer(docPosition, to)) break;

        }

    }

    matched_length   = 0;
    matched_line     = 0;
    matched_offset   = 0;
    matched_position = 0;
    return false;

}
