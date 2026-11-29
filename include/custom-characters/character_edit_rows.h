#ifndef CTR_CHARACTER_EDIT_ROWS_H
#define CTR_CHARACTER_EDIT_ROWS_H

/* Import includes the selector row; installed management omits it. Status,
   action and back have screen-specific meanings, while the fields are shared. */
enum CharacterEditRow
{
	CHARACTER_MENU_SELECTOR,
	CHARACTER_MENU_STATUS,
	CHARACTER_MENU_NAME,
	CHARACTER_MENU_SHORT_NAME,
	CHARACTER_MENU_AUTHOR,
	CHARACTER_MENU_BASE,
	CHARACTER_MENU_MODELS,
	CHARACTER_MENU_ACTION,
	CHARACTER_MENU_BACK,
	CHARACTER_MENU_ROWS,
};

enum { CHARACTER_MENU_INSTALLED_OFFSET = CHARACTER_MENU_STATUS };

#endif
