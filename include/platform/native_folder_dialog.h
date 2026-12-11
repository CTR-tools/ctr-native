#ifndef CTR_NATIVE_FOLDER_DIALOG_H
#define CTR_NATIVE_FOLDER_DIALOG_H

enum NativeFolderDialogResult
{
	NATIVE_FOLDER_DIALOG_PENDING,
	NATIVE_FOLDER_DIALOG_SELECTED,
	NATIVE_FOLDER_DIALOG_CANCELLED,
	NATIVE_FOLDER_DIALOG_ERROR,
};

int NativeFolderDialog_Open(void);
/* Shares the result/path accessors; only one native dialog is open. */
int NativeFileDialog_OpenPatch(void);
int NativeFileDialog_OpenImage(void);
int NativeFileDialog_OpenAdventureRules(void);
int NativeFileDialog_SaveAdventureRules(void);
enum NativeFolderDialogResult NativeFolderDialog_Result(void);
const char *NativeFolderDialog_Path(void);

#endif
