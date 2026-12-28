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

#include <unicode/edits.h>
#include "PlainTextSearch.h"

using PreFolder = bool (*)(std::string_view, std::string&, icu::Edits&);

namespace {


bool foldGerman(std::string_view source, std::string& folded, icu::Edits& edits) {

    const size_t len = source.size();

    bool changed = false;
    size_t copied = 0;     // count of bytes of source that have already been copied or translated

    for (size_t pos = 0; pos < len;) {

        // fast scan for the only two lead/marker bytes that can form a German umlaut:
        // 0xC3 (start of precomposed Ä/Ö/Ü/ä/ö/ü) or 0xCC (start of U+0308 combining diaeresis \xCC\x88)

        pos = source.find_first_of("\xC3\xCC", pos);
        if (pos == std::string_view::npos) break;

        // Precomposed Ä, Ö, Ü, ä, ö, ü (\xC3 followed by 84/96/9C/A4/B6/BC)

        if (source[pos] == '\xC3' && pos + 1 < len) {
            std::string_view repl;
            switch (source[pos + 1]) {
            case '\x84': repl = "Ae"; break; // Ä
            case '\x96': repl = "Oe"; break; // Ö
            case '\x9C': repl = "Ue"; break; // Ü
            case '\xA4': repl = "ae"; break; // ä
            case '\xB6': repl = "oe"; break; // ö
            case '\xBC': repl = "ue"; break; // ü
            default: pos += 2; continue;
            }
            if (!changed) {
                changed = true;
                folded.clear();
                folded.reserve(len + 16);
                edits.reset();
            }
            if (pos > copied) {
                folded.append(source.substr(copied, pos - copied));
                edits.addUnchanged(static_cast<int32_t>(pos - copied));
            }
            folded.append(repl);
            edits.addReplace(2, 2);
            pos += 2;
            copied = pos;
            continue;
        }

        // Possible A/O/U/a/o/u followed by U+0308 (\xCC\x88)

        if (pos > 0 && pos + 1 < len && source[pos + 1] == '\x88') {
            std::string_view repl;
            switch (source[pos - 1]) {
            case 'A': repl = "Ae"; break;
            case 'O': repl = "Oe"; break;
            case 'U': repl = "Ue"; break;
            case 'a': repl = "ae"; break;
            case 'o': repl = "oe"; break;
            case 'u': repl = "ue"; break;
            default: pos += 2; continue;
            }
            if (!changed) {
                changed = true;
                folded.clear();
                folded.reserve(len + 16);
                edits.reset();
            }
            if (pos - 1 > copied) {
                folded.append(source.substr(copied, pos - 1 - copied));
                edits.addUnchanged(static_cast<int32_t>(pos - 1 - copied));
            }
            folded.append(repl);
            edits.addReplace(3, 2);
            pos += 2;
            copied = pos;
            continue;
        }

        ++pos;

    }

    if (!changed) return false;
    if (len > copied) {
        folded.append(source.substr(copied, len - copied));
        edits.addUnchanged(static_cast<int32_t>(len - copied));
    }
    return true;

}


bool foldNordic(std::string_view source, std::string& folded, icu::Edits& edits) {

    const size_t len = source.size();

    bool changed = false;
    size_t copied = 0;

    for (size_t pos = 0; pos < len;) {

        // 0xC3: start of precomposed Å (\x85), Ø (\x98), å (\xA5), ø (\xB8)
        // 0xCC: start of U+030A combining ring above (\xCC\x8A)
        // 0xE2: start of U+212B Ångström sign (\xE2\x84\xAB)

        pos = source.find_first_of("\xC3\xCC\xE2", pos);
        if (pos == std::string_view::npos) break;

        if (source[pos] == '\xC3' && pos + 1 < len) {
            std::string_view repl;
            switch (source[pos + 1]) {
            case '\x85': repl = "Aa"; break; // Å
            case '\x98': repl = "Oe"; break; // Ø
            case '\xA5': repl = "aa"; break; // å
            case '\xB8': repl = "oe"; break; // ø
            default: pos += 2; continue;
            }
            if (!changed) {
                changed = true;
                folded.clear();
                folded.reserve(len + 16);
                edits.reset();
            }
            if (pos > copied) {
                folded.append(source.substr(copied, pos - copied));
                edits.addUnchanged(static_cast<int32_t>(pos - copied));
            }
            folded.append(repl);
            edits.addReplace(2, 2);
            pos += 2;
            copied = pos;
            continue;
        }

        // Possible A/a followed by U+030A (\xCC\x8A)

        if (source[pos] == '\xCC' && pos > 0 && pos + 1 < len && source[pos + 1] == '\x8A') {
            std::string_view repl;
            switch (source[pos - 1]) {
            case 'A': repl = "Aa"; break;
            case 'a': repl = "aa"; break;
            default: pos += 2; continue;
            }
            if (!changed) {
                changed = true;
                folded.clear();
                folded.reserve(len + 16);
                edits.reset();
            }
            if (pos - 1 > copied) {
                folded.append(source.substr(copied, pos - 1 - copied));
                edits.addUnchanged(static_cast<int32_t>(pos - 1 - copied));
            }
            folded.append(repl);
            edits.addReplace(3, 2);
            pos += 2;
            copied = pos;
            continue;
        }

        // U+212B Ångström sign (\xE2\x84\xAB), canonically equivalent to Å (U+00C5)

        if (source[pos] == '\xE2' && pos + 2 < len && source[pos + 1] == '\x84' && source[pos + 2] == '\xAB') {
            if (!changed) {
                changed = true;
                folded.clear();
                folded.reserve(len + 16);
                edits.reset();
            }
            if (pos > copied) {
                folded.append(source.substr(copied, pos - copied));
                edits.addUnchanged(static_cast<int32_t>(pos - copied));
            }
            folded.append("Aa");
            edits.addReplace(3, 2);
            pos += 3;
            copied = pos;
            continue;
        }

        ++pos;
    }

    if (!changed) return false;
    if (len > copied) {
        folded.append(source.substr(copied, len - copied));
        edits.addUnchanged(static_cast<int32_t>(len - copied));
    }
    return true;

}


}

PreFolder getPreFolder(const PlainTextSearch::Options& options) {
    if      (options.normalization == PlainTextSearch::Options::Normalization::German) return foldGerman;
    else if (options.normalization == PlainTextSearch::Options::Normalization::Nordic) return foldNordic;
    return 0;
}