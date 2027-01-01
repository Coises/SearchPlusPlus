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

#include <memory>
#include <vector>
#include "Framework/ScintillaCallEx.h"

class PlainTextSearch {

    struct State;
    std::unique_ptr<State> state;

public:

    struct Options {
        enum class Normalization { None, Canonical, IgnoreMarks, Compatible, CompatibleIgnoreMarks,
                                   ASCII, Nordic, German };
        Normalization normalization = Normalization::Canonical;
        bool ignoreCase = false;
        bool wholeWord  = false;
        bool operator==(const Options&) const = default;
    };

    PlainTextSearch();
    PlainTextSearch(Scintilla::ScintillaCall& sciCall);
    PlainTextSearch(std::string_view s, unsigned int codepage);
    PlainTextSearch(const PlainTextSearch& pts);
    ~PlainTextSearch();

    bool             can_search() const;
    std::string      error() const;
    bool             find(const std::string& s, const Options& p);
    void             invalidate(bool buffer = true);
    intptr_t         length() const;
    intptr_t         line() const;
    intptr_t         position() const;
    std::string_view view() const;
    intptr_t         vlen() const;
    std::vector<int> vlln() const;
    intptr_t         vpos() const;
    bool             search(int timeout = 0);
    bool             search(intptr_t from, intptr_t to, int timeout = 0);
    bool             setup(Scintilla::ScintillaCall& sciCall);
    bool             setup(std::string_view s, unsigned int codepage);

};