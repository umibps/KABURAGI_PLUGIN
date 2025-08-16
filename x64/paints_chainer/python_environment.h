#ifndef _INCLUDED_PYTHON_ENVIRONMENT_H_
#define _INCLUDED_PYTHON_ENVIRONMENT_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 AddEnvironmentValue関数
 環境変数に値を追加する
 引数
 value_name	: 値を追加する環境変数の名前
 value		: 追加する値
*/
extern void AddEnvironmentValue(const char* value_name, const char* value);

/*
 SetPythonEnvironment関数
 Pythonが実行できるように環境変数をセットする
 引数
 python_path	: Portable Pythonのパス
*/
extern void  SetPythonEnvironment(const char* python_path);

#ifdef __cplusplus
}
#endif

#endif	// #ifndef _INCLUDED_PYTHON_ENVIRONMENT_H_
