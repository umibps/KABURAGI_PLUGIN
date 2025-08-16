#ifndef _INCLUDED_TYPES_H_
#define _INCLUDED_TYPES_H_

#ifdef _MSC_VER
typedef char int8;
typedef unsigned char uint8;
typedef short int16;
typedef unsigned short uint16;
typedef long int32;
typedef unsigned long uint32;
typedef long long int64;
typedef unsigned long long uint64;
#else
# include <stdint.h>
typedef int8_t int8;
typedef uint8_t uint8;
typedef int16_t int16;
typedef uint16_t uint16;
typedef int32_t int32;
typedef uint32_t uint32;
typedef int64_t int64;
typedef uint64_t uint64;
#endif

typedef double FLOAT_T;

#endif	// #ifndef _INCLUDED_TYPES_H_
