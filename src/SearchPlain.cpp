// This file is part of Search++ (a plugin for Notepad++),
// Copyright 2026 by Randy Fellmy <https://www.coises.com/>.

// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// at your option any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include "Framework/UnicodeFormatTranslation.h"
#include "CommonData.h"
#include "ProgressInfo.h"
#include "PlainTextSearch.h"

void makeCharsVisible(Scintilla::Position cpMin, Scintilla::Position cpMax, bool applyWhenPeeking);


namespace {

struct ProgressInfoPlain : ProgressInfo {
    PlainTextSearch pts;
    std::string repl;
    Scintilla::Position offset = 0;
    ProgressInfoPlain(SearchRequest& req) : ProgressInfo(req) {}
};


SearchResult singleFind(SearchRequest& req, bool postReplace = false) {

    bool backward    = req.command.extent == SearchCommand::Backward;
    bool inSelection = !postReplace && req.command.scope == SearchCommand::Selection;
    bool wrap        = req.context->notFound();

    if (req.find.empty()) return req.error(L"Nothing to find.");
//    std::string find = req.find;
    
//    plugin.getScintillaPointers(req.sciText);
//    if (sci.CodePage() != CP_UTF8) find = fromWide(utf8to16(find));
//    Scintilla::FindOption searchFlags = Scintilla::FindOption::None;
//    if (data.wholeWord) searchFlags |= Scintilla::FindOption::WholeWord;
//    if (data.matchCase) searchFlags |= Scintilla::FindOption::MatchCase;
//    sci.SetSearchFlags(searchFlags);

    Scintilla::Position documentLength = sci.Length();
    Scintilla::Position searchFrom =
        backward ? (inSelection ? req.ranges.back() .cpMax : wrap ? documentLength : std::min(sci.Anchor(), sci.CurrentPos()))
                 : (inSelection ? req.ranges.front().cpMin : wrap ? 0              : std::max(sci.Anchor(), sci.CurrentPos()));

    PlainTextSearch::Options ptsopt;
    ptsopt.compatibility = data.compatMatch;
    ptsopt.ignoreCase    = !data.matchCase;
    ptsopt.ignoreMarks   = data.ignoreMarks;
    ptsopt.wholeWord     = data.wholeWord;
    PlainTextSearch pts(sci);
    pts.find(req.find, ptsopt);

    for (size_t range = 0; range < req.ranges.size(); ++range) {
        auto r = req.ranges[backward ? req.ranges.size() - 1 - range : range];

        if (pts.search(std::max(searchFrom, r.cpMin), r.cpMax))
            return req.found(pts.position(), pts.position() + pts.length(),
                !postReplace  ? L"Match found."
              : backward      ? L"Match replaced; previous match found."
                              : L"Match replaced; next match found.");


//        if (backward) {
//            if (searchFrom <= r.cpMin) continue;
//            sci.SetTargetRange(std::min(searchFrom, r.cpMax), r.cpMin);
//        }
//        else {
//            if (searchFrom >= r.cpMax) continue;
//            sci.SetTargetRange(std::max(searchFrom, r.cpMin), r.cpMax);
//
//        }
//        Scintilla::Position found = sci.SearchInTarget(find);
//        if (found >= 0)
//            return req.found(found, sci.TargetEnd(), !postReplace  ? L"Match found."
//                                                   : backward      ? L"Match replaced; previous match found."
//                                                                   : L"Match replaced; next match found.");
//        if (found < -1)
//            return req.error(L"A Scintilla search error occurred (SEARCHINTARGET returned " + std::to_wstring(found) + L").");
    }

    if (postReplace) return req.endRepl(L"Match replaced; no more matches found.");
    if (backward ? searchFrom >= req.ranges.back().cpMax : searchFrom <= req.ranges.front().cpMin) return req.notFound(
            req.command.scope == SearchCommand::Selection ? L"No matches found in selection."
          : req.command.scope == SearchCommand::Region    ? L"No matches found in marked text."
                                                          : L"No matches found in entire document.");
    else return req.notFound(
            req.command.scope == SearchCommand::Selection ? L"No matches found in selection."
          : req.command.scope == SearchCommand::Region    ? L"No matches found. (Find again to search all marked text.)"
                                                          : L"No matches found. (Find again to search entire document.)");

}


SearchResult singleReplace(SearchRequest& req) {

    if (!req.context->found()) return singleFind(req);
    
    req.context->clear();

    std::string repl = req.repl;
    plugin.getScintillaPointers(req.sciText);
    if (sci.CodePage() != CP_UTF8) repl = fromWide(utf8to16(repl));

    sci.TargetFromSelection();
    sci.ReplaceTarget(repl);

    Scintilla::Position start = sci.TargetStart();
    Scintilla::Position end   = sci.TargetEnd();
    if (req.command.scope == SearchCommand::Scope::Region && start != end) {
        sci.SetIndicatorCurrent(data.markIndicator);
        sci.SetIndicatorValue(1);
        sci.IndicatorFillRange(start, end - start);
    }
    if (req.command.verb == SearchCommand::ReplStop) return req.replaced(start, end, L"Match replaced.");
    sci.SetSel(start, end);
    return singleFind(req, true);

}


bool progressiveSearch(ProgressInfo& pi) {

    auto& count    = pi.count;
    auto& position = pi.position;
    auto& rangeEnd = pi.rangeEnd;
    auto& req      = pi.req;

    ProgressInfoPlain& pip = static_cast<ProgressInfoPlain&>(pi);
    auto& offset = pip.offset;

    if (pi.rangeIndex >= req.ranges.size()) return false;
    Scintilla::CharacterRangeFull r = req.ranges[pi.rangeIndex];
    Scintilla::Position scanMax = std::min(rangeEnd, r.cpMax);
    if (position >= scanMax) return false;
    
    bool searchSuccess = pip.pts.search(position + offset, scanMax + offset);

    if (searchSuccess) {
        Scintilla::Position found = pip.pts.position();
        Scintilla::Position length = pip.pts.length();
        Scintilla::Position foundEnd = found + length;
        position = foundEnd - offset;
        ++count;
        pip.preClear();
        switch (req.command.verb) {
        case SearchCommand::FindAll:
            pip.documentMatches.add(found, foundEnd);
            break;
        case SearchCommand::Select:
            if (count == 1 && sci.Selections() == 1 && sci.SelectionEmpty()) pi.req.scrollIntoView(found, position);
            else {
                if (count == 1) {
                    pi.req.scrollIntoView(found, position, false);
                    sci.AddSelection(position, found);
                }
                else {
                    makeCharsVisible(found, position, false);
                    int mainSelection = sci.MainSelection();
                    sci.AddSelection(position, found);
                    sci.SetMainSelection(mainSelection);
                }
            }
            break;
        case SearchCommand::Show:
            makeCharsVisible(found, position, true);
            sci.SetIndicatorCurrent(data.showIndicator);
            sci.SetIndicatorValue(1);
            sci.IndicatorFillRange(found, length);
            break;
        case SearchCommand::Mark:
            sci.SetIndicatorCurrent(data.markIndicator);
            sci.SetIndicatorValue(1);
            sci.IndicatorFillRange(found, length);
            if (data.markAlsoBookmarks) {
                Scintilla::Line line1 = sci.LineFromPosition(found);
                Scintilla::Line line2 = data.bookmarksFirst || length < 2 ? line1 : sci.LineFromPosition(found + length - 1);
                for (Scintilla::Line line = line1; line <= line2; ++line)
                    if (!(sci.MarkerGet(line) & (1 << data.bookMarker))) sci.MarkerAdd(line, data.bookMarker);
            }
            break;
        case SearchCommand::ReplaceAll:
            sci.ReplaceTarget(pip.repl);
            if (req.command.scope == SearchCommand::Scope::Region && !pip.repl.empty()) {
                sci.SetIndicatorCurrent(data.markIndicator);
                sci.SetIndicatorValue(1);
                sci.IndicatorFillRange(found, pip.repl.length());
            }
            pip.offset += pip.repl.length() - length;
            break;
        default:;
        }
    }

    if (!searchSuccess || position >= r.cpMax) {
        if (++pi.rangeIndex >= req.ranges.size()) return false;
        position = req.ranges[pi.rangeIndex].cpMin;
    }

    return position < rangeEnd;

}


SearchResult multipleSearch(SearchRequest& req) {
    if (req.find.empty()) return req.error(L"Nothing to find.");
    PlainTextSearch::Options ptsopt;
    ptsopt.compatibility = data.compatMatch;
    ptsopt.ignoreCase    = !data.matchCase;
    ptsopt.ignoreMarks   = data.ignoreMarks;
    ptsopt.wholeWord     = data.wholeWord;
    ProgressInfoPlain pip(req);
    plugin.getScintillaPointers(req.sciText);
    pip.pts.setup(sci);
    if (!pip.pts.find(req.find, ptsopt)) return SearchResult(L"Cannot search with the specified string and options.");
    sci.SetIndicatorCurrent(data.markIndicator);
    sci.SetIndicatorValue(1);
    if (auto cp = sci.CodePage(); cp != CP_UTF8) pip.repl = fromWide(utf8to16(req.repl), cp);
                                            else pip.repl = req.repl;
    pip.exec(progressiveSearch);
    return pip.result;
}


void openDocumentsPrepare(ProgressInfo& pi) {
    ProgressInfoPlain& pip = static_cast<ProgressInfoPlain&>(pi);
    pip.offset = 0;
    pip.pts.setup(sci);
    if (auto cp = sci.CodePage(); cp != CP_UTF8) pip.repl = fromWide(utf8to16(pip.req.repl), cp);
                                            else pip.repl = pip.req.repl;
}


SearchResult openDocumentsSearch(SearchRequest& req) {
    if (req.find.empty()) return req.error(L"Nothing to find.");
    PlainTextSearch::Options ptsopt;
    ptsopt.compatibility = data.compatMatch;
    ptsopt.ignoreCase    = !data.matchCase;
    ptsopt.ignoreMarks   = data.ignoreMarks;
    ptsopt.wholeWord     = data.wholeWord;
    ProgressInfoPlain pip(req);
    if (!pip.pts.find(req.find, ptsopt)) return SearchResult(L"Cannot search with the specified string and options.");
    pip.openDocuments(progressiveSearch, openDocumentsPrepare);
    return pip.result;
}

}


SearchResult searchPlain(SearchRequest& req) {
    switch (req.command.verb) {
    case SearchCommand::Find:
        switch (req.command.extent) {
        case SearchCommand::Forward:
        case SearchCommand::Backward:
            return singleFind(req);
        default:
            return SearchResult(L"Command not implemented.");
        }
    case SearchCommand::Replace:
    case SearchCommand::ReplStop:
        switch (req.command.extent) {
        case SearchCommand::Forward:
        case SearchCommand::Backward:
            return singleReplace(req);
        default:
            return SearchResult(L"Command not implemented.");
        }
    case SearchCommand::Count:
    case SearchCommand::FindAll:
    case SearchCommand::Mark:
    case SearchCommand::Select:
    case SearchCommand::Show:
    case SearchCommand::ReplaceAll:
        switch (req.command.extent) {
        case SearchCommand::All:
        case SearchCommand::Before:
        case SearchCommand::After:
            return multipleSearch(req);
        case SearchCommand::View:
        case SearchCommand::Open:
            return openDocumentsSearch(req);
        default:
            return SearchResult(L"Command not implemented.");
        }
    default:
        return SearchResult(L"Command not implemented.");
    }
}