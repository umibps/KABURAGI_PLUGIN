#ifndef _INCLUDED_INITIALIZE_H_
#define _INCLUDED_INITIALIZE_H_

#include "../../application.h"
#include "label.h"
#include "plug_in.h"

/*
* Initialize関数
* プラグインの初期化処理
* 引数
* plug_in	: プラグインを管理する構造体
* app		: アプリケーションを管理する構造体
* label		: UIのラベル文字列データ
*/
extern void Initialize(PLUG_IN_DATA* plug_in, APPLICATION* app, FILE_VIEW_LABEL* label);

#endif	// #ifndef _INCLUDED_INITIALIZE_H_
