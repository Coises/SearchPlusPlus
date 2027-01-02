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

using PreFolder = bool (*)(std::string_view, std::string&, icu::Edits&);
PreFolder getPreFolder(const PlainTextSearch::Options& options);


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
        if (w[wp-1] == lf) return wp * 2;
        if (w[wp-1] == cr) return w[wp] == lf ? wp * 2 + 2 : wp * 2;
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

constexpr std::string_view foldASCII(UChar32 cp) noexcept {
    switch (cp) {
    case 0x00A6: return "|" ;  // ¦
    case 0x00AB: return "\"";  // «
    case 0x00AD: return ""  ;  // SOFT HYPHEN
    case 0x00B1: return "+-";  // ±
    case 0x00B7: return "." ;  // ·
    case 0x00BB: return "\"";  // »
    case 0x00C6: return "AE";  // Æ
    case 0x00D0: return "D" ;  // Ð
    case 0x00D7: return "x" ;  // ×
    case 0x00D8: return "O" ;  // Ø
    case 0x00DE: return "TH";  // Þ
    case 0x00DF: return "ss";  // ß
    case 0x00E6: return "ae";  // æ
    case 0x00F0: return "d" ;  // ð
    case 0x00F7: return "/" ;  // ÷
    case 0x00F8: return "o" ;  // ø
    case 0x00FE: return "th";  // þ
    case 0x0110: return "D" ;  // Đ
    case 0x0111: return "d" ;  // đ
    case 0x0126: return "H" ;  // Ħ
    case 0x0127: return "h" ;  // ħ
    case 0x0131: return "i" ;  // ı
    case 0x0132: return "IJ";  // Ĳ
    case 0x0133: return "ij";  // ĳ
    case 0x0138: return "k" ;  // ĸ
    case 0x0141: return "L" ;  // Ł
    case 0x0142: return "l" ;  // ł
    case 0x014A: return "NG";  // Ŋ
    case 0x014B: return "ng";  // ŋ
    case 0x0152: return "OE";  // Œ
    case 0x0153: return "oe";  // œ
    case 0x0166: return "T" ;  // Ŧ
    case 0x0167: return "t" ;  // ŧ
    case 0x0180: return "b" ;  // ƀ
    case 0x0181: return "B" ;  // Ɓ
    case 0x0186: return "O" ;  // Ɔ
    case 0x0187: return "C" ;  // Ƈ
    case 0x0188: return "c" ;  // ƈ
    case 0x018A: return "D" ;  // Ɗ
    case 0x018F: return "E" ;  // Ə
    case 0x0190: return "E" ;  // Ɛ
    case 0x0191: return "F" ;  // Ƒ
    case 0x0192: return "f" ;  // ƒ
    case 0x0193: return "G" ;  // Ɠ
    case 0x0197: return "I" ;  // Ɨ
    case 0x0198: return "K" ;  // Ƙ
    case 0x0199: return "k" ;  // ƙ
    case 0x019D: return "N" ;  // Ɲ
    case 0x019F: return "O" ;  // Ɵ
    case 0x01A4: return "P" ;  // Ƥ
    case 0x01A5: return "p" ;  // ƥ
    case 0x01A9: return "SH";  // Ʃ
    case 0x01AC: return "T" ;  // Ƭ
    case 0x01AD: return "t" ;  // ƭ
    case 0x01AE: return "T" ;  // Ʈ
    case 0x01B2: return "V" ;  // Ʋ
    case 0x01B3: return "Y" ;  // Ƴ
    case 0x01B4: return "y" ;  // ƴ
    case 0x01B5: return "Z" ;  // Ƶ
    case 0x01B6: return "z" ;  // ƶ
    case 0x01B7: return "ZH";  // Ʒ
    case 0x0243: return "B" ;  // Ƀ
    case 0x0246: return "E" ;  // Ɇ
    case 0x0247: return "e" ;  // ɇ
    case 0x0248: return "J" ;  // Ɉ
    case 0x0249: return "j" ;  // ɉ
    case 0x024C: return "R" ;  // Ɍ
    case 0x024D: return "r" ;  // ɍ
    case 0x024E: return "Y" ;  // Ɏ
    case 0x024F: return "y" ;  // ɏ
    case 0x0253: return "b" ;  // ɓ
    case 0x0254: return "o" ;  // ɔ
    case 0x0257: return "d" ;  // ɗ
    case 0x0259: return "e" ;  // ə
    case 0x025B: return "e" ;  // ɛ
    case 0x0260: return "g" ;  // ɠ
    case 0x0268: return "i" ;  // ɨ
    case 0x0272: return "n" ;  // ɲ
    case 0x0275: return "o" ;  // ɵ
    case 0x0283: return "sh";  // ʃ
    case 0x0288: return "t" ;  // ʈ
    case 0x028B: return "v" ;  // ʋ
    case 0x0292: return "zh";  // ʒ
    case 0x02BB: return "'" ;  // ʻ
    case 0x02BC: return "'" ;  // ʼ
    case 0x02C6: return "^" ;  // ˆ
    case 0x02C8: return "'" ;  // ˈ
    case 0x02CA: return "'" ;  // ˊ
    case 0x02CB: return "'" ;  // ˋ
    case 0x02DC: return "~" ;  // ˜
    case 0x1E9E: return "SS";  // ẞ
    case 0x200B: return ""  ;  // ZERO WIDTH SPACE
    case 0x200C: return ""  ;  // ZWNJ
    case 0x200D: return ""  ;  // ZWJ
    case 0x2010: return "-" ;  // ‐
    case 0x2011: return "-" ;  // ‑
    case 0x2012: return "-" ;  // ‒
    case 0x2013: return "-" ;  // –
    case 0x2014: return "-" ;  // —
    case 0x2015: return "-" ;  // ―
    case 0x2018: return "'" ;  // ‘
    case 0x2019: return "'" ;  // ’
    case 0x201A: return "'" ;  // ‚
    case 0x201B: return "'" ;  // ‛
    case 0x201C: return "\"";  // “
    case 0x201D: return "\"";  // ”
    case 0x201E: return "\"";  // „
    case 0x201F: return "\"";  // ‟
    case 0x2022: return "." ;  // •
    case 0x2023: return ">" ;  // ‣
    case 0x2027: return "." ;  // ‧
    case 0x2032: return "'" ;  // ′
    case 0x2033: return "\"";  // ″
    case 0x2039: return "'" ;  // ‹
    case 0x203A: return "'" ;  // ›
    case 0x2043: return "-" ;  // ⁃
    case 0x2044: return "/" ;  // ⁄
    case 0x2060: return ""  ;  // WORD JOINER
    case 0x2190: return "<-";  // ←
    case 0x2192: return "->";  // →
    case 0x2194: return "<->"; // ↔
    case 0x2212: return "-" ;  // −
    case 0x2215: return "/" ;  // ∕
    case 0x2219: return "." ;  // ∙
    case 0x223C: return "~" ;  // ∼
    case 0x2248: return "~" ;  // ≈
    case 0x2260: return "!=";  // ≠
    case 0x2264: return "<=";  // ≤
    case 0x2265: return ">=";  // ≥
    case 0x25E6: return "." ;  // ◦
    case 0x3001: return "," ;  // 、
    case 0x3002: return "." ;  // 。
    case 0x300C: return "\"";  // 「
    case 0x300D: return "\"";  // 」
    case 0x300E: return "'" ;  // 『
    case 0x300F: return "'" ;  // 』
    case 0xFEFF: return ""  ;  // BOM
    }
    return std::string_view();
}

struct Buffer {
    std::string text;           // the searchable text in the buffer
    std::string_view utf;       // view of the source text if contiguous UTF-8, otherwise view of utf8buffer
    std::string utf8buffer;     // when the source is not contiguous UTF-8, the source translated to UTF-8
    icu::Edits utfEdits;        // edits table for translation from utf positions to source positions
    icu::Edits edits;           // edits table for translation from searchable text positions to utf positions
    std::vector<int> linemap;   // starting position within buffer of each line in buffer; first entry = 0, last = end of buffer
    intptr_t length   = 0;      // length of source represented in this buffer
    intptr_t line     = 0;      // source line (counting from zero) in which the buffer starts
    intptr_t position = 0;      // byte position in the document or file at which this buffer starts
    int doc2utf(int p);         // convert a document/file position to a utf position
    int utf2doc(int p);         // convert a utf position to a document/file position
    int buf2utf(int p);         // convert a buffer position to a utf position
    int utf2buf(int p);         // convert a utf position to a buffer position
    int buf2doc(int p);         // convert a buffer position to a document/file position
    int doc2buf(int p);         // convert a document/file position to a buffer position
    void invalidate();          // reset this buffer to an empty state / mark it as unusable
    bool verify(int p, int q);  // verify that p and q represent positions that match input character boundaries
};

int Buffer::doc2utf(int p) {
    if (!utfEdits.hasChanges()) return p;
    if (p <= 0) return 0;
    if (p >= length) return static_cast<int>(utf.length());
    auto it = utfEdits.getFineIterator();
    UErrorCode ec = U_ZERO_ERROR;
    return it.destinationIndexFromSourceIndex(p, ec);
}

int Buffer::utf2doc(int p) {
    if (!utfEdits.hasChanges()) return p;
    if (p <= 0) return 0;
    if (static_cast<size_t>(p) >= utf.length()) return static_cast<int>(length);
    auto it = utfEdits.getFineIterator();
    UErrorCode ec = U_ZERO_ERROR;
    return it.sourceIndexFromDestinationIndex(p, ec);
}

int Buffer::buf2utf(int p) {
    if (!edits.hasChanges()) return p;
    if (p <= 0) return 0;
    if (static_cast<size_t>(p) >= text.length()) return static_cast<int>(utf.length());
    auto it = edits.getFineIterator();
    UErrorCode ec = U_ZERO_ERROR;
    return it.sourceIndexFromDestinationIndex(p, ec);
}

int Buffer::utf2buf(int p) {
    if (!edits.hasChanges()) return p;
    if (p <= 0) return 0;
    if (p >= static_cast<int>(utf.length())) return static_cast<int>(text.length());
    auto it = edits.getFineIterator();
    UErrorCode ec = U_ZERO_ERROR;
    return it.destinationIndexFromSourceIndex(p, ec);
}

int Buffer::buf2doc(int p) { return utf2doc(buf2utf(p)); }
int Buffer::doc2buf(int p) { return utf2buf(doc2utf(p)); }

void Buffer::invalidate() {
    text.clear();
    utf = std::string_view();
    utf8buffer.clear();
    utfEdits.reset();
    edits.reset();
    linemap.clear();
    length = line = position = 0;
}

bool Buffer::verify(int p, int q) {
    int u;
    if (!edits.hasChanges() && !utfEdits.hasChanges()) return true;
    UErrorCode status = U_ZERO_ERROR;
    icu::Edits::Iterator it = edits.getFineIterator();
    icu::Edits::Iterator iu = utfEdits.getFineIterator();
    if (edits.hasChanges()) {
        if (!it.findDestinationIndex(p, status) || U_FAILURE(status)) return false;
        if (it.hasChange() && it.destinationIndex() < p) return false;
        u = it.sourceIndex();
    }
    else u = p;
    if (utfEdits.hasChanges()) {
        if (!iu.findDestinationIndex(u, status) || U_FAILURE(status)) return false;
        if (iu.hasChange() && iu.destinationIndex() < u) return false;
    }
    if (q == p || q == static_cast<int>(text.length())) return true;
    if (edits.hasChanges()) {
        if (!it.findDestinationIndex(q, status) || U_FAILURE(status)) return false;
        if (it.hasChange() && it.destinationIndex() < q) return false;
        u = it.sourceIndex();
    }
    else u = q;
    if (utfEdits.hasChanges()) {
        if (!iu.findDestinationIndex(u, status) || U_FAILURE(status)) return false;
        if (iu.hasChange() && iu.destinationIndex() < u) return false;
    }
    return true;
}

struct Needle {
    std::string raw;           // search needle as given to find(...) (always UTF-8)
    std::string matching;      // search needle after normalizing and folding
    std::vector<int> linemap;  // starting position within needle of each line; first entry = 0
};

struct OptionsExt : PlainTextSearch::Options {
    PreFolder preFolder = 0;
    bool ascii  = false;
    bool compat = false;
    bool strip  = false;
    void extend(const PlainTextSearch::Options& simpleOptions);
};

void OptionsExt::extend(const PlainTextSearch::Options& simpleOptions) {
    static_cast<Options&>(*this) = simpleOptions;
    ascii  = normalization >= Normalization::ASCII;
    compat = normalization >= Normalization::Compatible;
    strip  = ascii || normalization == Normalization::IgnoreMarks
                   || normalization == Normalization::CompatibleIgnoreMarks; 
    preFolder = getPreFolder(*this);
}

}


struct PlainTextSearch::State {

    Scintilla::ScintillaCall* scip = 0;
    intptr_t     end = 0;
    intptr_t     gap = 0;
    const char*  pt1 = 0;
    const char*  pt2 = 0;

    unsigned int codepage = 0;
    UConverter*  converter = 0;
    enum class EncodingType { None, UTF8, UTF16, SBCS, DBCS } encodingType = EncodingType::None;

    const icu::Normalizer2* norm = 0;

    Buffer     buffer;
    Needle     needle;
    OptionsExt options;

    std::string work1, work2;             // these variables
    std::u16string work3;                 // avoid reallocation
    icu::Edits edits1, edits2, edits3;    // each time
    std::vector<int32_t> offsets1;        // a new buffer
    icu::BreakIterator* wordBreaker = 0;  // is processed
    UText* wordUText = 0;

    std::string_view matched_view;
    intptr_t matched_length   = 0;
    intptr_t matched_line     = 0;
    intptr_t matched_position = 0;
    intptr_t length_in_view   = 0;
    intptr_t position_in_view = 0;

    std::string error_message;

    State() = default;
    State(const State& s) : needle(s.needle), norm(s.norm), options(s.options) {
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

    bool fillBuffer();
    bool foldnorm(std::string_view source, std::string& result, std::vector<int>& linemap, icu::Edits* edits);
    bool getBuffer(intptr_t from, intptr_t to, int highThreshold = 0x10000, int slop = 0x400);
    bool getBufferBack(intptr_t from, intptr_t to, int highThreshold = 0x10000, int slop = 0x400);
    void reset();
    void resetMatch();
    bool search(intptr_t from, intptr_t to, uint64_t timeout);
    bool searchBack(intptr_t from, intptr_t to, uint64_t timeout);
    bool setCodepageAndConverter(unsigned int cp);

};


void PlainTextSearch::State::reset() {
    buffer.invalidate();
    end = gap = 0;
    pt1 = pt2 = 0;
    scip = 0;
    resetMatch();
    error_message.clear();
}

void PlainTextSearch::State::resetMatch() {
    matched_length   = 0;
    matched_line     = 0;
    matched_position = 0;
    matched_view     = std::string_view();
    length_in_view   = 0;
    position_in_view = 0;
}


bool PlainTextSearch::State::setCodepageAndConverter(unsigned int cp) {
    if (cp == CP_ACP || cp == CP_THREAD_ACP) cp = GetACP();
    if (converter) {
        if (cp == codepage) {
            ucnv_reset(converter);
            return true;
        }
        ucnv_close(converter);
        converter = 0;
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
        encodingType = cpi.MaxCharSize == 1 ? EncodingType::SBCS : EncodingType::DBCS;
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
                    error_message = "Setup failed: encoding/codepage not recognized.";
                    return false;
                }
            }
        }
    }
    }
    return true;
}


PlainTextSearch::PlainTextSearch() {}

PlainTextSearch::PlainTextSearch(Scintilla::ScintillaCall& sciCall) { setup(sciCall); }

PlainTextSearch::PlainTextSearch(std::string_view s, unsigned int codepage) { setup(s, codepage); }

PlainTextSearch::PlainTextSearch(const PlainTextSearch& pts) { if (pts.state) state = std::make_unique<State>(*pts.state); }

PlainTextSearch::~PlainTextSearch() {}

bool PlainTextSearch::can_search() const {
    if (!state) return false;
    if (state->needle.matching.empty()) {
        state->error_message = "Nothing to find.";
        return false;
    }
    if (state->encodingType == State::EncodingType::None) {
        state->error_message = "Setup failed: encoding/codepage not recognized.";
        return false;
    }
    state->ensureValid();
    if (state->end == 0) {
        state->error_message = "Empty document; nothing to search.";
        return false;
    }
    state->error_message.clear();
    return true;
}

void PlainTextSearch::invalidate(bool buffer) {
    if (state) {
        if (buffer) state->buffer.invalidate();
        if (state->scip) {
            state->end = state->gap = 0;
            state->pt1 = state->pt2 = 0;
        }
        state->matched_view     = std::string_view();
        state->length_in_view   = 0;
        state->position_in_view = 0;
    }
}

std::string PlainTextSearch::error() const {
    if (state) return state->error_message;
    return "PlainTextSearch has not been initialized (neither find nor setup has been called).";
}

intptr_t         PlainTextSearch::length  () const { return state ? state->matched_length   : 0; }
intptr_t         PlainTextSearch::line    () const { return state ? state->matched_line     : 0; }
intptr_t         PlainTextSearch::position() const { return state ? state->matched_position : 0; }
std::string_view PlainTextSearch::view    () const { return state ? state->matched_view     : std::string_view(); }
intptr_t         PlainTextSearch::vlen    () const { return state ? state->length_in_view   : 0; }
intptr_t         PlainTextSearch::vpos    () const { return state ? state->position_in_view : 0; }

std::vector<int> PlainTextSearch::vlln() const {
    std::vector<int> map;
    if (!state || state->buffer.linemap.empty()) return map;
    size_t n = state->needle.linemap.size();
    if (!n) return map;
    if (state->needle.linemap.back() == static_cast<int>(state->needle.matching.length())) --n;
    if (n == 1) map.push_back(static_cast<int>(state->matched_view.length()));
    if (n <= 1) return map;
    map.reserve(n);
    int prev = static_cast<int>(state->matched_view.data() - state->buffer.utf.data());
    int tlen = 0;
    for (size_t i = 1; i < n; ++i) {
        int len = state->buffer.buf2utf(state->buffer.linemap[state->matched_line - state->buffer.line + i]) - prev;
        map.push_back(len);
        tlen += len;
    }
    if (tlen < static_cast<int>(state->matched_view.length())) map.push_back(static_cast<int>(state->matched_view.length()) - tlen);
    return map;
}

bool PlainTextSearch::search(int timeout) {
    if (!state) return false;
    state->error_message.clear();
    if (can_search()) {
        uint64_t timeBreak = timeout > 0 ? GetTickCount64() + timeout : 0;
        intptr_t from = state->matched_position + state->matched_length;
        if (state->getBuffer(from, state->end)) return state->search(from, state->end, timeBreak);
    }
    state->resetMatch();
    return false;
}

bool PlainTextSearch::search(intptr_t from, intptr_t to, int timeout) {
    if (!state) return false;
    state->error_message.clear();
    if (!state->scip) state->error_message =
        "PlainTextSearch::search cannot be called with from/to positions except when searching a Scintilla document.";
    else if (can_search()) {
        uint64_t timeBreak = timeout > 0 ? GetTickCount64() + timeout : 0;
        if (from < to) if (state->getBuffer(from, to)) return state->search(from, to, timeBreak);
        if (from > to) if (state->getBufferBack(from, to)) return state->searchBack(from, to, timeBreak);
    }
    state->resetMatch();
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
    state->end = state->gap = (codepage == 1200 || codepage == 1201 ? s.length() & ~size_t{1} : s.length());
    return state->setCodepageAndConverter(codepage);
}


bool PlainTextSearch::find(const std::string& s, const Options& simpleOptions) {

    if (state) invalidate();
    else state = std::make_unique<State>();
    if (s.empty()) {
        state->error_message = "Nothing to find.";
        return false;
    }

    Needle& needle = state->needle;
    OptionsExt& options = state->options;

    needle.matching.clear();
    needle.raw = s;
    options.extend(simpleOptions);

    if (options.normalization == Options::Normalization::None) state->norm = 0;
    else if (options.compat) {
        UErrorCode ec = U_ZERO_ERROR;
        state->norm = (options.ignoreCase || options.strip)
            ? icu::Normalizer2::getNFKDInstance(ec)
            : icu::Normalizer2::getNFKCInstance(ec);
        if (U_FAILURE(ec)) {
            state->error_message = "PlainTextSearch encountered an unexpected error: could not get a normalizer.";
            return false;
        }
    }
    else {
        UErrorCode ec = U_ZERO_ERROR;
        state->norm = (options.ignoreCase || options.strip)
            ? icu::Normalizer2::getNFDInstance(ec)
            : icu::Normalizer2::getNFCInstance(ec);
        if (U_FAILURE(ec)) {
            state->error_message = "PlainTextSearch encountered an unexpected error: could not get a normalizer.";
            return false;
        }
    }

    if (options.wholeWord && !state->wordBreaker) {
        UErrorCode ec = U_ZERO_ERROR;
        state->wordBreaker = icu::BreakIterator::createWordInstance(icu::Locale::getRoot(), ec);
        if (U_FAILURE(ec)) {
            state->error_message = "PlainTextSearch encountered an unexpected error: could not create a word iterator.";
            return false;
        }
    }

    if (!state->foldnorm(needle.raw, needle.matching, needle.linemap, 0)) {
        needle.matching.clear();
        return false;
    }

    if (!needle.matching.empty()) return true;
    state->error_message = "After normalization and stripping combining marks there is nothing to find.";
    return false;

}


// getBuffer makes a buffer available for searching by taking a range of characters
// from the source document or file, converting it to UTF-8 and normalizing it as
// required by the search options. Buffers always begin and end at line boundaries.
// 
// from: the first position in the document or file to be searched
// 
// to: one past the last position in the document or file expected to be useful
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


bool PlainTextSearch::State::getBuffer(intptr_t from, intptr_t to, int highThreshold, int slop) {

    error_message = "PlainTextSearch encountered an unexpected error: early validation in getBuffer failed.";
    if (from < 0 || to <= from) return false;
    if (!scip && from != 0 && (from < buffer.position || from > buffer.position + buffer.length)) return false;
    ensureValid();
    if (from >= end) return false;
    error_message.clear();

    // Determine whether the existing buffer satisfies the request; no buffer can satisfy
    // the request; or a new buffer is to be fetched.

    if (from >= buffer.position && from < buffer.position + buffer.length) {
        bool containsTo = to <= buffer.position + buffer.length;
        intptr_t matchable = containsTo ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : buffer.text.length();
        matchable -= buffer.doc2buf(static_cast<int>(from - buffer.position));
        if (matchable >= static_cast<intptr_t>(needle.matching.length())) return true;
        if (containsTo || buffer.position + buffer.length == end) return false;
    }

    resetMatch();

    // Find the new values that will be assigned to buffer.position, buffer.line and buffer.offset
    // before modifying the existing buffer.

    intptr_t origin = 0;
    intptr_t newLine = 0;

    if (from > 0) {
        if (scip) {
            newLine = scip->LineFromPosition(from);
            origin = scip->PositionFromLine(newLine);
            ensureValid(true);
        }
        else {
            if (from == buffer.position + buffer.length) /* next buffer */ {
                newLine = buffer.line + buffer.linemap.size() - 1;
                origin = from;
            }
            else /* overlapping buffer */ {
                auto it = std::ranges::upper_bound(buffer.linemap, buffer.doc2buf(static_cast<int>(from - buffer.position))) - 1;
                ptrdiff_t skip = std::distance(buffer.linemap.begin(), it);
                if (skip) {
                    newLine = buffer.line + skip;
                    origin = buffer.position + buffer.buf2doc(*it);
                }
                else {
                    newLine = buffer.line;
                    origin = buffer.position;
                }
            }
        }
    }

    // Choose the buffer length. This is in a loop because while it is unlikely, it is possible
    // for the first attempt to yield fewer characters than needle.matching.length().

    for (intptr_t targetBufferEnd = from + 16 + (encodingType == EncodingType::UTF16 ? 3 : 2) * needle.matching.length()
        ;;targetBufferEnd += std::max<intptr_t>(buffer.length, highThreshold)) {

        intptr_t target = std::min(to, std::max(targetBufferEnd, from + highThreshold));
        buffer.line = newLine;
        buffer.position = origin;
        if (target + slop >= end) buffer.length = end - origin;
        else {
            // intptr_t stop = std::max(origin + highThreshold, target + slop); FIX: Check this and try shrinking if passed?
            intptr_t p;
            if (scip) {
                p = scip->PositionFromLine(scip->LineFromPosition(target) + 1);
                ensureValid(true);
            }
            else p = nextNewLine(std::string_view(pt1, end), codepage, target);
            if (p - origin > 0x40000000) {
                buffer.invalidate();
                error_message = "A line in this file is over one gigabyte in length. PlainTextSearch cannot process it.";
                // FIX: This error message is not strictly true; if the span from "from" to target
                // straddles line breaks, both ends go outward and this triggers if all those lines
                // together are greater than 1 GiB. The existing code never shrinks the from-target
                // span, even if that causes failure when failure is not necessary.
                // Fixing this will probably be contingent on treating multi-line search needles
                // as a vector of strings rather than a single string.
                return false;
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
        wordBreaker->setText(wordUText, ec);
        if (U_FAILURE(ec)) {
            buffer.invalidate();
            error_message = "PlainTextSearch encountered an unexpected error: setting up a word break iterator failed.";
            return false;
        }
    }

    return true;

}


bool PlainTextSearch::State::getBufferBack(intptr_t from, intptr_t to, int highThreshold, int slop) {

    error_message = "PlainTextSearch encountered an unexpected error: early validation in getBufferBack failed.";
    if (!scip || from <= 0 || from <= to) return false;
    ensureValid();
    if (from > end) return false;
    error_message.clear();
    if (to < 0) to = 0;

    // Determine whether the existing buffer satisfies the request; no buffer can satisfy
    // the request; or a new buffer is to be fetched.

    if (from > buffer.position && from <= buffer.position + buffer.length) {
        bool containsTo = to >= buffer.position;
        intptr_t matchable = buffer.doc2buf(static_cast<int>(from - buffer.position));
        matchable -= containsTo ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : 0;
        if (matchable >= static_cast<intptr_t>(needle.matching.length())) return true;
        if (containsTo || buffer.position == 0) return false;
    }

    resetMatch();

    // Find the source position that will correspond to the end of the new buffer.

    intptr_t origin = scip->PositionFromLine(scip->LineFromPosition(from - 1) + 1);

    // Choose the buffer length. This is in a loop because while it is unlikely, it is possible
    // for the first attempt to yield fewer characters than needle.matching.length().

    for (intptr_t targetBufferBegin = from - 16 - (encodingType == EncodingType::UTF16 ? 3 : 2) * needle.matching.length()
        ;;targetBufferBegin -= std::max<intptr_t>(buffer.length, highThreshold)) {

        intptr_t target = std::max(to, std::min(targetBufferBegin, from - highThreshold));
        if (target <= slop) {
            buffer.length = origin;
            buffer.line = buffer.position = 0;
        }
        else {
            // intptr_t stop = std::max(origin - highThreshold, target - slop);  FIX: Check this and try shrinking if passed?
            buffer.line = scip->LineFromPosition(target);
            buffer.position = scip->PositionFromLine(buffer.line);
            buffer.length = origin - buffer.position;
            if (buffer.length > 0x40000000) {
                buffer.invalidate();
                // FIX: This error message is not strictly true; if the span from target to "from"
                // straddles line breaks, both ends go outward and this triggers if all those lines
                // together are greater than 1 GiB. The existing code never shrinks the target-from
                // span, even if that causes failure when failure is not necessary.
                // Fixing this will probably be contingent on treating multi-line search needles
                // as a vector of strings rather than a single string.
                error_message = "A line in this file is over one gigabyte in length. PlainTextSearch cannot process it.";
                return false;
            }
        }

        ensureValid(true);
        if (!fillBuffer()) /* something went very wrong; we can't continue */ {
            buffer.invalidate();
            return false;
        }

        bool containsTo = to >= buffer.position;
        intptr_t matchable = buffer.doc2buf(static_cast<int>(from - buffer.position));
        matchable -= containsTo ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : 0;
        if (matchable >= static_cast<intptr_t>(needle.matching.length())) break;
        if (containsTo || buffer.position == 0) {
            buffer.invalidate();
            return false;
        }

        // buffer.text is required to contain at least as much text preceding
        // the position corresponding to "from" as the length of needle.matching.
        // Usually either that will be the case or there won't be enough text before
        // "to" or the end of the document or file to match, in which case control
        // will not reach this point.

        // In the rare case in which control does reach this point, the buffer size
        // was limited by std::min(targetBufferBegin, from - highThreshold) but
        // normalization "collapsed" the source text so far that no match is
        // possible. In that case we reduce targetBufferBegin and try again. Eventually
        // either enough text will be found, or "to" or the beginning of the document
        // will become the limiting factor and getBuffer will return false.

    }

    if (options.wholeWord && wordBreaker) {
        UErrorCode ec = U_ZERO_ERROR;
        wordUText = utext_openUTF8(wordUText, buffer.text.data(), static_cast<int64_t>(buffer.text.length()), &ec);
        wordBreaker->setText(wordUText, ec);
        if (U_FAILURE(ec)) {
            buffer.invalidate();
            error_message = "PlainTextSearch encountered an unexpected error: setting up a word break iterator failed.";
            return false;
        }
    }

    return true;

}


bool PlainTextSearch::State::fillBuffer() {

    intptr_t bufferEnd = buffer.position + buffer.length;
    buffer.utfEdits.reset();

    if (encodingType == EncodingType::UTF8) {

        if (bufferEnd <= gap) buffer.utf = std::string_view(pt1 + buffer.position, buffer.length);
        else if (buffer.position >= gap) buffer.utf = std::string_view(pt2 + buffer.position, buffer.length);
        else {
            buffer.utf8buffer.reserve(buffer.length);
            buffer.utf8buffer.assign(pt1 + buffer.position, gap - buffer.position);
            buffer.utf8buffer.append(pt2 + gap, bufferEnd - gap);
            buffer.utf = std::string_view(buffer.utf8buffer);
        }
        buffer.utfEdits.addUnchanged(static_cast<int>(buffer.length));

    }

    else if (encodingType == EncodingType::UTF16) {
        if ((reinterpret_cast<intptr_t>(pt1 + buffer.position) & 1) || (buffer.length & 1)) {
            error_message = "PlainTextSearch encountered an unexpected error: UTF-16 buffer not aligned.";
            return false;
        }
        buffer.utf8buffer.clear();
        buffer.utf8buffer.reserve(buffer.length + buffer.length / 2); // typical upper bound
        const uint8_t* p1 = reinterpret_cast<const unsigned char*>(pt1) + buffer.position + (codepage == 1200 ? 0 : 1);
        const uint8_t* p2 = reinterpret_cast<const unsigned char*>(pt1) + buffer.position + (codepage == 1200 ? 1 : 0);
        const uint8_t* pe = reinterpret_cast<const unsigned char*>(pt1) + buffer.position + buffer.length;
        while (p1 < pe) {
            if (!*p2 && !(*p1 & 0x80)) {
                buffer.utf8buffer.push_back(*p1);
                buffer.utfEdits.addReplace(2, 1);
                p1 += 2;
                p2 += 2;
                continue;
            }
            if (*p2 < 8) {
                uint16_t c = *p1 | (*p2 << 8);
                buffer.utf8buffer.push_back(static_cast<char>((c >> 6) | 0xC0));
                buffer.utf8buffer.push_back(static_cast<char>((c & 0x3F) | 0x80));
                buffer.utfEdits.addReplace(2, 2);
                p1 += 2;
                p2 += 2;
                continue;
            }
            if (*p2 < 0xD8 || *p2 >= 0xE0) {
                uint16_t c = *p1 | (*p2 << 8);
                buffer.utf8buffer.push_back(static_cast<char>((c >> 12) | 0xE0));
                buffer.utf8buffer.push_back(static_cast<char>(((c >> 6) & 0x3F) | 0x80));
                buffer.utf8buffer.push_back(static_cast<char>((c & 0x3F) | 0x80));
                buffer.utfEdits.addReplace(2, 3);
                p1 += 2;
                p2 += 2;
                continue;
            }
            if (*p2 >= 0xD8 && *p2 < 0xDC && p2 + 2 < pe && *(p2 + 2) >= 0xDC && *(p2 + 2) < 0xE0) {
                uint16_t c1 = *p1 | (*p2 << 8);
                uint16_t c2 = *(p1 + 2) | (*(p2 + 2) << 8);
                char32_t u = ((static_cast<char32_t>(c1 & 0x3FF) << 10) | static_cast<char32_t>(c2 & 0x03FF)) + 0x10000;
                buffer.utf8buffer.push_back(static_cast<char>((u >> 18) | 0xF0));
                buffer.utf8buffer.push_back(static_cast<char>(((u >> 12) & 0x3F) | 0x80));
                buffer.utf8buffer.push_back(static_cast<char>(((u >> 6) & 0x3F) | 0x80));
                buffer.utf8buffer.push_back(static_cast<char>((u & 0x3F) | 0x80));
                buffer.utfEdits.addReplace(4, 4);
                p1 += 4;
                p2 += 4;
                continue;
            }
            buffer.utf8buffer += "\xEF\xBF\xBD";
            buffer.utfEdits.addReplace(2, 3);
            p1 += 2;
            p2 += 2;
        }
        buffer.utf = std::string_view(buffer.utf8buffer);
    }

    else /* legacy codepage */ {

        // TO DO: This is inefficient for the common case when most characters are ASCII. Redesign needed.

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

        buffer.utf8buffer.clear();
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
            buffer.utf8buffer.append(utf8Char, utf8CharLen);
            while (i < len3 && (i_src_off == -1 || i_src_off == char_src_off)) /* legacy char -> multiple Unicode code points */ {
                U16_NEXT(work3.data(), i, len3, cp);
                i_src_off = i < offsetBreakIndex || offsets1[i] < 0 ? offsets1[i] : offsets1[i] + offsetBreakValue;
                int extra = 0;
                U8_APPEND(utf8Char, extra, 4, cp, is_error);
                buffer.utf8buffer.append(utf8Char, extra);
                utf8CharLen += extra;
            }
            int nextOffset = (i < len3) ? i_src_off : static_cast<int>(buffer.length);
            if (nextOffset < sourceOffset) nextOffset = sourceOffset;
            int src_bytes = nextOffset - sourceOffset;
            sourceOffset = nextOffset;
            if (src_bytes == 1 && utf8CharLen == 1) buffer.utfEdits.addUnchanged(1);
            else buffer.utfEdits.addReplace(src_bytes, utf8CharLen);
        }

        if (sourceOffset < buffer.length) buffer.utfEdits.addReplace(static_cast<int>(buffer.length) - sourceOffset, 0);
        buffer.utf = std::string_view(buffer.utf8buffer);

    }

    return foldnorm(buffer.utf, buffer.text, buffer.linemap, &buffer.edits);

}


bool PlainTextSearch::State::foldnorm(std::string_view source, std::string& result, std::vector<int>& linemap, icu::Edits* edits) {

    if (options.normalization == Options::Normalization::None) {

        if (edits) edits->reset();

        if (options.ignoreCase) {
            result.clear();
            icu::StringByteSink<std::string> sink(&result);
            UErrorCode ec = U_ZERO_ERROR;
            icu::CaseMap::utf8Fold(0, icu::StringPiece(source.data(), static_cast<int32_t>(source.length())), sink, edits, ec);
            if (U_FAILURE(ec)) {
                error_message = "PlainTextSearch encountered an unexpected error: case folding failed.";
                return false;
            }
        }
        else result = source;

        linemap = {0};
        for (size_t p = 0; (p = result.find_first_of("\r\n", p)) != std::string::npos;) {
            if (result[p] == '\n') linemap.push_back(static_cast<int>(++p));
            else if (++p < result.length() && result[p] == '\n') linemap.push_back(static_cast<int>(++p));
            else linemap.push_back(static_cast<int>(p));
        }
        return true;

    }

    std::string_view prefolded;
    edits1.reset();
    if (options.preFolder && options.preFolder(source, work1, edits1)) prefolded = std::string_view(work1);
                                                                  else prefolded = source;

    work2.clear();
    edits2.reset();
    {
        icu::StringByteSink<std::string> sink(&work2);
        UErrorCode ec = U_ZERO_ERROR;
        norm->normalizeUTF8(0, icu::StringPiece(prefolded.data(), static_cast<int32_t>(prefolded.length())), sink, &edits2, ec);
        if (U_FAILURE(ec)) {
            error_message = "PlainTextSearch encountered an unexpected error: normalization failed.";
            return false;
        }
    }

    if (!composeEdits(edits3, edits1, edits2)) {
        error_message = "PlainTextSearch encountered an unexpected error: composeEdits (1) failed.";
        return false;
    }

    work1.clear();
    edits1.reset();
    if (options.ignoreCase) {
        icu::StringByteSink<std::string> sink(&work1);
        UErrorCode ec = U_ZERO_ERROR;
        icu::CaseMap::utf8Fold(0, icu::StringPiece(work2.data(), static_cast<int32_t>(work2.length())), sink, &edits1, ec);
        if (U_FAILURE(ec)) {
            error_message = "PlainTextSearch encountered an unexpected error: case folding failed.";
            return false;
        }
    }
    else work1.swap(work2);

    if (!composeEdits(edits2, edits3, edits1)) {
        error_message = "PlainTextSearch encountered an unexpected error: composeEdits (2) failed.";
        return false;
    }

    result.clear();
    result.reserve(work1.size());
    edits1.reset();
    linemap = {0};

    for (int i = 0; i < static_cast<int>(work1.length());) {
        if (options.strip && (work1[i] & 0x80)) {
            int j = i;
            UChar32 u;
            U8_NEXT(work1.data(), i, static_cast<int>(work1.length()), u);
            if (U_GET_GC_MASK(u) & U_GC_M_MASK) {
                edits1.addReplace(i - j, 0);
                continue;
            }
            if (options.ascii) {
                std::string_view v = foldASCII(u);
                if (v.data()) {
                    result += v;
                    edits1.addReplace(i - j, static_cast<int>(v.length()));
                    continue;
                }
            }
            result.append(work1.data() + j, i - j);
            edits1.addUnchanged(i - j);
            continue;
        }
        if (work1[i] == '\r') {
            result += '\n';
            linemap.push_back(static_cast<int>(result.length()));
            if (++i == static_cast<int>(work1.length()) || work1[i] != '\n') edits1.addReplace(1, 1);
            else {
                edits1.addReplace(2, 1);
                ++i;
            }
            continue;
        }
        if (work1[i] == '\n') linemap.push_back(static_cast<int>(result.length() + 1));
        result += work1[i++];
        edits1.addUnchanged(1);
    }

    if (edits) if (!composeEdits(*edits, edits2, edits1)) {
        error_message = "PlainTextSearch encountered an unexpected error: composeEdits (3) failed.";
        return false;
    }

    return true;

}


bool PlainTextSearch::State::search(intptr_t from, intptr_t to, uint64_t timeout) {

    if (from >= buffer.position && from < buffer.position + buffer.length && to > from) {

        for (intptr_t docPosition = from;;) {

            size_t bufferTo = to - buffer.position < buffer.length
                            ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : buffer.text.length();
            std::string_view text = std::string_view(buffer.text).substr(0, bufferTo);
        
            for (size_t p = buffer.doc2buf(static_cast<int>(docPosition - buffer.position));
                 (p = text.find(needle.matching, p)) != std::string::npos;) {
        
                int q = static_cast<int>(p + needle.matching.length());
                int r = static_cast<int>(p);

                if (!buffer.verify(r, q)) {
                    U8_FWD_1(buffer.text.data(), r, static_cast<int>(buffer.text.length()));
                    p = r;
                    continue;
                }
        
                if (!options.strip && q < static_cast<int>(buffer.text.length())) {
                    UChar32 u;
                    int t = q;
                    U8_NEXT(buffer.text.data(), t, static_cast<int>(buffer.text.length()), u);
                    if (U_GET_GC_MASK(u) & U_GC_M_MASK) {
                        U8_FWD_1(buffer.text.data(), r, static_cast<int>(buffer.text.length()));
                        p = r;
                        continue;
                    }
                }
        
                if (options.wholeWord) {
                    if ( (r != 0 && !safeWord(buffer.text[r - 1]) && !wordBreaker->isBoundary(r))
                      || (q != static_cast<int>(buffer.text.length()) && !safeWord(buffer.text[q]) && !wordBreaker->isBoundary(q)) ) {
                        U8_FWD_1(buffer.text.data(), r, static_cast<int>(buffer.text.length()));
                        p = r;
                        continue;
                    }
                }

                int u1 = buffer.buf2utf(r);
                int u2 = buffer.buf2utf(q);
                int mp = buffer.utf2doc(u1);
                matched_position = mp + buffer.position;
                matched_length = buffer.utf2doc(u2) - mp;
                auto it1 = std::ranges::upper_bound(buffer.linemap, r) - 1;
                auto it2 = std::ranges::upper_bound(buffer.linemap, q);
                int view1 = buffer.buf2utf(*it1);
                int view2 = it2 == buffer.linemap.end() ? static_cast<int>(buffer.utf.length()) : buffer.buf2utf(*it2);
                matched_line = std::distance(buffer.linemap.begin(), it1) + buffer.line;
                matched_view = buffer.utf.substr(view1, view2 - view1);
                length_in_view = u2 - u1;
                position_in_view = u1 - view1;
                return true;
        
            }
        
            intptr_t bufferEnd = buffer.position + buffer.length;
            if (bufferEnd >= end || bufferEnd >= to) break;

            if (needle.linemap.size() > 1) {
                int t = static_cast<int>(buffer.text.length() - needle.matching.length());
                U8_FWD_1(buffer.text.data(), t, static_cast<int>(buffer.text.length()));
                docPosition = std::max(buffer.position + buffer.buf2doc(t), docPosition + 1);
            }
            else docPosition = bufferEnd;
        
            if (timeout && GetTickCount64() >= timeout) {
                resetMatch();
                matched_position = docPosition;
                return true;
            }
        
            if (!getBuffer(docPosition, to)) break;
        
        }

    }

    resetMatch();
    return false;

}


bool PlainTextSearch::State::searchBack(intptr_t from, intptr_t to, uint64_t timeout) {

    if (from > buffer.position && from <= buffer.position + buffer.length && to < from) {

        for (intptr_t docPosition = from;;) {

            size_t bufferFrom = buffer.doc2buf(static_cast<int>(docPosition - buffer.position));
            size_t bufferTo = to - buffer.position > 0
                            ? buffer.doc2buf(static_cast<int>(to - buffer.position)) : 0;
            std::string_view text = std::string_view(buffer.text).substr(bufferTo, bufferFrom - bufferTo);

            for (size_t p = bufferFrom - bufferTo; (p = text.rfind(needle.matching, p)) != std::string::npos;) {

                int q = static_cast<int>(p + needle.matching.length() + bufferTo);
                int r = static_cast<int>(p + bufferTo);

                if (!buffer.verify(r, q)) {
                    if (!p) break;
                    U8_BACK_1(reinterpret_cast<uint8_t*>(buffer.text.data()), 0, r);
                    p = r - bufferTo;
                    continue;
                }

                if (!options.strip && q < static_cast<int>(buffer.text.length())) {
                    UChar32 u;
                    int t = q;
                    U8_NEXT(buffer.text.data(), t, static_cast<int>(buffer.text.length()), u);
                    if (U_GET_GC_MASK(u) & U_GC_M_MASK) {
                        if (!p) break;
                        U8_BACK_1(reinterpret_cast<uint8_t*>(buffer.text.data()), 0, r);
                        p = r - bufferTo;
                        continue;
                    }
                }

                if (options.wholeWord) {
                    if ( (r != 0 && !safeWord(buffer.text[r - 1]) && !wordBreaker->isBoundary(r))
                        || (q != static_cast<int>(buffer.text.length()) && !safeWord(buffer.text[q]) && !wordBreaker->isBoundary(q)) ) {
                        if (!p) break;
                        U8_BACK_1(reinterpret_cast<uint8_t*>(buffer.text.data()), 0, r);
                        p = r - bufferTo;
                        continue;
                    }
                }

                int u1 = buffer.buf2utf(r);
                int u2 = buffer.buf2utf(q);
                int mp = buffer.utf2doc(u1);
                matched_position = mp + buffer.position;
                matched_length = buffer.utf2doc(u2) - mp;
                auto it1 = std::ranges::upper_bound(buffer.linemap, r) - 1;
                auto it2 = std::ranges::upper_bound(buffer.linemap, q);
                int view1 = buffer.buf2utf(*it1);
                int view2 = it2 == buffer.linemap.end() ? static_cast<int>(buffer.utf.length()) : buffer.buf2utf(*it2);
                matched_line = std::distance(buffer.linemap.begin(), it1) + buffer.line;
                matched_view = buffer.utf.substr(view1, view2 - view1);
                length_in_view = u2 - u1;
                position_in_view = u1 - view1;
                return true;

            }

            if (!buffer.position || buffer.position <= to) break;

            if (needle.linemap.size() > 1) {
                int t = static_cast<int>(needle.matching.length());
                U8_BACK_1(reinterpret_cast<uint8_t*>(buffer.text.data()), 0, t);
                docPosition = buffer.position + buffer.buf2doc(t);
            }
            else docPosition = buffer.position;

            if (timeout && GetTickCount64() >= timeout) {
                resetMatch();
                matched_position = docPosition;
                return true;
            }

            if (!getBufferBack(docPosition, to)) break;

        }

    }

    resetMatch();
    return false;

}
