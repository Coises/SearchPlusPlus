# Search++: An enhanced search plugin for Notepad++

## Version 0.9.0.1 -- December 29th, 2026

* Fix incorrect display of trailing blank markers in history in context menus.

* Avoid triggering a secondary exception during recovery when Notepad++ closes due to an exception it cannot isolate.

* Add a Normalization drop-down list for plain text searches. Options include matching with Unicode canonical or compatibility equivalence, ignoring accents, and using full ASCII folding.

## Version 0.8 -- November 3rd, 2026

* Fix failure to handle hidden lines markers correctly when executing **Show** commands with **Always hide all lines...** not checked and when executing the **Show only lines with shown text** command on the **Tools** menu.

* Track and restore first line and last line hidden states across tab changes.

* Add **Spy (temporarily show hidden lines)** toggle to the **Tools** menu. When spy mode is on all lines are visible even though the markers for hidden lines and collapsed folding groups remain; hidden lines can be restored by toggling spy mode off again.

* Replace the **Reset** button in the **Expand visible** configuration dialog with a **Tools** button. Make Tools menu keyboard shortcuts work in that dialog.

* General reassignment of shortcut keys for greater consistency. Quite a few things have changed, so it is important to check the help, the community thread and/or the **Tools** menu and the Find and Replace box context menus for the new assignments if you use keyboard shortcuts in Search++. I regret the disruption; hopefully this will be a one-time change, and keyboard shortcuts will stay the same after this.

## Version 0.7.2 -- October 15th, 2026

* Correct failure to find a zero-length match at the end of a file, selection or span of marked text when the previous match included last character of the file, selection or span of marked text.

* Condense **Tools** | **Synchronize** sub-menu.

* Implement **Tools** | **Expand visible** configure tool window.

* Keep use of hidden lines in Search++ (almost) consistent with the way Notepad++ handles hidden lines and fold points. Hidden lines now show unhide margin markers. Hidden lines stay hidden after leaving and returning to a tab (except for the first and last line, which Search++ **Hide all lines** and implicit hide before **Show** commands hide, but Notepad++ native actions never do).

* Stepwise searches, **Select** and **Show** commands, and clicking on a match in the results window now properly unfold collapsed sections when necessary to show a match.

## Version 0.7.1 -- October 3rd, 2026

* Fix incorrect decoding of surrogate pairs in UTF-16 files when using Search in Files.

* Fix failure to apply regex customizations (named classes ignore case insensitivity, \\X follows Unicode standard) when searching UTF-16 files using Search in Files.

* Fix Replace All doesn’t add to replace box history.

* Improve efficiency of search in files for file encodings other than UTF-8 when the files have long lines with multiple matches per line.

* More accurate updates to progress (percent) monitoring in Search in Files when there are long lines with multiple matches per line.

* Make right-click equivalent to Shift+click in menus.

* Add **Configure bookmarks** dialog, accessible from the **Tools** menu, offering options regarding bookmark handling when **Bookmark lines when marking text** is active.

* Add **Synchronize marks and bookmarks** sub-menu on the **Tools** menu.

## Version 0.7 -- September 20th, 2026

* Use different styles for **Mark** and **Show**. This helps keep **Mark** and **Show** cleanly separated, and it makes **Always hide all lines and remove Show style from text before Show command** behave more as one would expect with the default scope **Show** command, without introducing an inconsistency with the way other default scope commands behave.

* Add several commands to the **Tools** menu, including support for the new Show style and more ability to manipulate Marked text. Some shortcuts have changed: most underlined menu characters and associated shortcut keys now match.

* **Expand visible** on the Tools menu gives a rudimentary ability to show context for matches when using the **Show** command. Each expand visible action adds a line to the beginning and end of each visible block of text.

* Add **Find**, **Replace** and **Show tools** to the main plugin menu. These commands are not very useful from the menu itself, but adding them makes it possible to set Notepad++ keyboard shortcuts for them.

* Correct a fault in **Show All Lines** from the **Tools** menu that caused unexpected scrolling behavior. Improve the logic for vertical positioning when using **Show All Lines**.

## Version 0.6.6 -- September 8th, 2026

* Add tab icons to the docking search dialog and the results list. (When you have more than one dialog docked to the same edge in Notepad++, the icon shows on the tabs that are not active.)

* Fix an error (present since version 0.6) that caused the count of files containing a match in the status message when counting or searching in Files in View or in Open Documents to be one too large.

* Various internal updates to Find in Files to make it more robust against I/O errors, with better error reporting.

## Version 0.6.5 -- August 16th, 2026

* Update to ICU 78.3 and use static linking for ICU. This is expected to fix problems some testers have had running Search++ on older systems or on minimal Windows installs (like Windows Sandbox). For most users there will be no functional difference.

## Version 0.6.4 -- August 15th, 2026

* Fix an error that could cause regular expression replacements to contain random incorrect characters.

## Version 0.6.3.1 -- July 23rd, 2026

* Fix a pair of errors that caused incorrect results when non-BPM characters were used in a regex replacement string and when a capture group included invalid UTF-8.

* Fix problematic behavior for Show file in explorer on context menu for the file list in the Search in Files dialog when the file list is large. The action could become sluggish or fail to complete and interfere with other activity.

* Handle absolute file paths larger than MAX_PATH.

* Avoid "configuration file for this plugin was edited" when running multiple instances of Notepad++: only save when the last instance is closing.

## Version 0.6.2 -- July 14th, 2026

* Fix a critical error that caused ICU searches to crash Notepad++.
* Fix unwanted characters appearing at the ends of lines in the Results list with Notepad++ rendering mode GDI.
* Fix regression of line ending symbols being in text color instead of white space color, and switch the CRLF symbol in GDI mode to one that hopefully renders more consistently.

## Version 0.6.1 -- July 12th, 2026

* Various enhancements to the Search++ Results list, including adding more detail to the search headers, implementing an “automatically purge” toggle and recognizing single-click in the margin.

## Version 0.6 -- July 5th, 2026

* Add **Search in Files**. Find in files works, Replace in files is not yet implemented.
* Various fixes to minor issues as I have come across them.

## Version 0.5.5 -- April 24th, 2026

* Fix Replace All with ICU search engine should give "Command not implemented" message.
* Copy current line indicator and caret settings from active document to Find and Replace box and search results list.
* Use a more distinct symbol for "in selection" scope on command buttons.
* Make messages for Mark and Show commands more accurate when there are null matches.

## Version 0.5.4 -- April 18th, 2026

* Fix bookmarks and Show command not working with ICU search engine.
* Fix unwanted control character inserted when focus is in Find or Replace box and a keyboard shortcut is used to activate a Tools menu command that opens a dialog.
* Use a custom font for button symbols.

## Version 0.5.3 -- April 11th, 2026

* Avoid a crash when searching **in Marked Text in Open Documents** or **in Marked Text in Documents in this View** and a document has no marked text.
* Fix button menus overlapping the button when the button is near the bottom of the screen. This could cause inadvertent activation of the last menu option.
* Make the Scintilla controls (Find box, Replace box and Results list) change colors when dark mode changes. Fix some visibility problems for caret and found text indicators in dark mode.
* Make **Show All** on the **Tools** menu scroll current position or selection into view.
* Add toggles **Bookmark lines when marking text** and **Jump to next match after Replace** to **Tools** menu.
* Add keyboard shortcuts for most **Tools** menu items.
* Condense the **Replace** button menu and coordinate with the new **Jump to next match after Replace** toggle.

## Version 0.5.2 -- April 8th, 2026

* Fix display of **Settings**: **Mark style** drop-down in dark mode.
* Add a dialog to resist accidentally clicking the Tools menu options to remove marks from documents in view or from all open documents.
* Rearrange [Settings](https://coises.github.io/SearchPlusPlus/help.htm#settings) dialog and add four new settings:
    - Fill after Search... menu command or shortcut even if search dialog is already visible.
    - Allow default Select command to Select in Selection.
    - When eligible selection and marks are present, default search is within selection.
    - Allow default Mark command to Mark in Marked Text.
* Make commands that explicitly specify in Selection or in Marked Text show a failure message (rather than fall back to Whole Document) if there is no selection or marked text.
* Remove **Before** and **After** commands without an explicit scope from command button menus.
* Convert active document to marks (when that setting is checked) only on successful match.
* Change names of stepwise replace commands to **Replace (then find)** and **Replace (then wait)**.
* Update and clarify documentation, particularly the [Search commands](https://coises.github.io/SearchPlusPlus/help.htm#commands) section.
* Fix adding to selection not working when the selection is a rectangular selection. Add note to help regarding unexpected results when adding to existing selections.

## Version 0.5.1 -- April 5th, 2026

* Fix Select Before and After not working.
* Enhance clearing behavior (whether implicit or checked in Settings dialog): don't clear selections, unmark text or hide lines if no matches are found.
* Fix Select Marked Text (formerly Mark -> Selections) on Tools menu including an extra, empty selection.
* Add items to the Tools menu to copy marked text and to remove marks from open documents and documents in this view. Rename some items, hopefully making them more clear. Disable some items when there is nothing to which to apply them.

## Version 0.5 -- April 2nd, 2026

* Add "in Open Documents" and "in Documents in this View" variants of Count, Find All, Mark and Replace All.
* Add ellipsis and balloon tip on hover for status messages that don't fit; some improvements in the text of status messages.
* Don't restrict default ("smart") Mark commands to marked text.
* Miscellaneous changes to wording and layout on command button menus to try to make it make more sense.
* Documentation updates.

## Version 0.4 -- March 30th, 2026

* Add wide layout for better top/bottom docking. Improve layout handling and make sure non-docking dialogs aren't sized too small.
* Add settings (checked by default) to focus the document after Select commands and after Show commands.
* Make behavior of general navigation commands (Ctrl/Ctrl+Shift + H/N/O) more consistent.
* Update documentation.

## Version 0.3 -- March 28th, 2026

* Fix error that caused backward searches to fail in some cases.
* Fix replaced marked text not being marked in some cases.
* Make Shift+click on Find and Replace buttons reverse direction for Plain text searches.
* Add functions to clear the search results list.
* Clarify the search results list context menu a bit.
* Update help file for changes. Clarify the effect of stepwise search in selection.

## Version 0.2 -- March 27th, 2026

* Fix failure to reset `match` counter after a Replace All.
* Add missing logic to make Replace Before and Replace After work properly after stepwise Find or Replace.
* Remember the contents of the Find and Replace boxes between Notepad++ sessions. Sychronize Find and Replace box contents and all settings accurately when switching between the docking dialog and the non-docking dialog.
* Add to the help file to clarify the special cases for Replace Before/After and what does and doesn’t reset the `match` counter. Correct broken links to this project on GitHub in the help file.
* Fix some mistakes in the GitHub project setup: some ICU4C files that were needed were not included, and some that were not needed were included.

## Version 0.1 -- March 25th, 2026

* First release. Still a work in progress.
