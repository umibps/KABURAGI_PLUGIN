// Visual Studio 2005以降では古いとされる関数を使用するので
	// 警告が出ないようにする
#if defined _MSC_VER && _MSC_VER >= 1400
# define _CRT_SECURE_NO_DEPRECATE
# define _CRT_NONSTDC_NO_DEPRECATE
#endif

#include <stdio.h>
#include <stdlib.h>

#define COMMAND_BUFFER_SIZE 4096

#ifdef __cplusplus
extern "C" {
#endif

static void NewEnvironmentValue(const char* value_name, const char* value)
{
	char str[COMMAND_BUFFER_SIZE];
	(void)sprintf(str, "%s=%s", value_name, value);
	(void)putenv(str);
}

/*
 AddEnvironmentValue関数
 環境変数に値を追加する
 引数
 value_name	: 値を追加する環境変数の名前
 value		: 追加する値
*/
void AddEnvironmentValue(const char* value_name, const char* value)
{
	char *before_value;
	before_value = getenv(value_name);
	if(before_value == NULL)
	{
		NewEnvironmentValue(value_name, value);
	}
	else
	{	
		char str[COMMAND_BUFFER_SIZE];
		(void)sprintf(str, "%s=%s;%s", value_name, before_value, value);
		(void)putenv(str);
	}
}

/*
 SetPythonEnvironment関数
 Pythonが実行できるように環境変数をセットする
 引数
 python_path	: Portable Pythonのパス
*/
void  SetPythonEnvironment(const char* python_path)
{
#if defined(_WIN32) || defined(WIN32)
	NewEnvironmentValue("PATH", python_path);
	//NewEnvironmentValue("PYTHONHOME", python_path);
	NewEnvironmentValue("PYTHONPATH", python_path);
	{
		char python_lib_path[COMMAND_BUFFER_SIZE];

		(void)sprintf(python_lib_path, "%s\\DLLs", python_path);
		AddEnvironmentValue("PYTHONPATH", python_lib_path);

		(void)sprintf(python_lib_path, "%s\\Lib", python_path);
		AddEnvironmentValue("PYTHONPATH", python_lib_path);

		(void)sprintf(python_lib_path, "%s\\Lib\\site-packages", python_path);
		AddEnvironmentValue("PYTHONPATH", python_lib_path);

		(void)sprintf(python_lib_path, "%s\\Lib\\ppp.py", python_path);
		NewEnvironmentValue("PYTHONSTARTUP", python_lib_path);
	}
#endif
}

#ifdef __cplusplus
}
#endif
