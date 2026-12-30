/* Ctrl-N starts a selection and accepting a Find leaves the caret at the hit.
 * ROW_TABLE_LIMIT bounds one contiguous row-table allocation in bytes. */
#ifndef PROFILE_H
#define PROFILE_H
#define EDITOR_NAME "KEDIT"
#define HELP_HINT "F1 Help  Ctrl-S Save  Ctrl-F Find  Ctrl-Q Quit"
#define SELECT_HINT "Ctrl-N marks text. Move to extend selection."
#define LATCH_SELECTION 1
#define ROW_TABLE_LIMIT 65520UL
#define SEARCH_DEFAULT_FOLDED 0
#define SEARCH_SELECTS_MATCH 0
#define FIND_EXACT_LABEL "Find: "
#define REPLACE_EXACT_LABEL "Replace all: "
#define editorReadSearchKey editorReadKey
#endif
