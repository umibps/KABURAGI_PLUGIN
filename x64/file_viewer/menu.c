// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include "plug_in.h"
#include "label.h"

/*
* MenuBarNew関数
* メニューバーを作成する
* 引数
* label		: プラグイで使用するラベルの文字列データ
* plug_in	: プラグインを管理する構造体
* 返り値
*	メニューバーウィジェット
*/
GtkWidget* MenuBarNew(FILE_VIEW_LABEL* label, PLUG_IN_DATA* plug_in)
{
	// メニューバー
	GtkWidget *menu_bar;
	// メニューアイテムと下の階層への対応
	GtkWidget *menu, *menu_item, *sub_menu;
	// メニューに使う文字列格納
	char buff[2048];

	// メニューバー作成
	menu_bar = gtk_menu_bar_new();

	// 「ファイル」メニュー
	(void)sprintf(buff, "_%s(_F)", label->menu.file);
	menu_item = gtk_menu_item_new_with_mnemonic(buff);
	gtk_menu_shell_append(GTK_MENU_SHELL(menu_bar), menu_item);

	// 「ファイル」メニューの下にサブメニュー作成
	menu = gtk_menu_new();
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(menu_item), menu);

	// 「開く」
	(void)sprintf(buff, "%s", label->menu.open);
	menu_item = gtk_menu_item_new_with_mnemonic(buff);
	gtk_menu_shell_append(GTK_MENU_SHELL(menu), menu_item);

	// 「開く」の下にサブメニュー作成
	sub_menu = gtk_menu_new();
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(menu_item), sub_menu);

	// 「フォルダを開く」
	(void)sprintf(buff, "%s", label->menu.dir_open);
	menu_item = gtk_menu_item_new_with_mnemonic(buff);
	gtk_menu_shell_append(GTK_MENU_SHELL(sub_menu), menu_item);

	return menu_bar;
}
