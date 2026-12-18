// Template, 2026 IGAD Edition
// Get the latest version from: https://github.com/jbikker/tmpl8
// IGAD/NHTV/BUAS/UU - Jacco Bikker - 2006-2026

// A precompiled header speeds up compilation by precompiling stable code.
// The content in this file is source code that you will likely not change
// for your project. More info:
// www.codeproject.com/Articles/1188975/How-to-Optimize-Compilation-Times-with-Precompil

#pragma once

// common C++ headers
#include <cstdio>				// printf, FILE
#include <cstdarg>				// va_list
#include <cstdlib>				// malloc, aligned_alloc, exit
#include <cstring>				// memset, strlen
#include <chrono>				// timing: struct Timer depends on this
#include <fstream>				// file i/o
#include <vector>				// standard template library std::vector
#include <algorithm>			// standard algorithms for stl containers
#include <string>				// strings
// #include <thread>			// currently unused; enable to use Windows threads.
#include <math.h>				// c standard math library
#include <assert.h>				// runtime assertions

// header for AVX, and every technology before it.
// if your CPU does not support this (unlikely), include the appropriate header instead.
// see: https://stackoverflow.com/a/11228864/2844473
#include <immintrin.h>

// shorthand for basic types
typedef unsigned char uchar;
typedef unsigned int uint;
typedef unsigned short ushort;
typedef unsigned short half;

// low-level: aligned memory allocations
#ifdef _MSC_VER
#define ALIGN( x ) __declspec( align( x ) )
#define MALLOC64( x ) ( ( x ) == 0 ? 0 : _aligned_malloc( ( x ), 64 ) )
#define FREE64( x ) _aligned_free( x )
#else
#define ALIGN( x ) __attribute__( ( aligned( x ) ) )
#define MALLOC64( x ) ( ( x ) == 0 ? 0 : aligned_alloc( 64, ( x ) ) )
#define FREE64( x ) free( x )
#endif
#if defined(__GNUC__) && (__GNUC__ >= 4)
#define CHECK_RESULT __attribute__ ((warn_unused_result))
#elif defined(_MSC_VER) && (_MSC_VER >= 1700)
#define CHECK_RESULT _Check_return_
#else
#define CHECK_RESULT
#endif

// math classes
#include "tmpl8math.h"

// template headers
#include "surface.h"

// clang-format off

// windows.h: disable a few things to speed up compilation.
#ifdef _WIN32
#define NOMINMAX
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#define VC_EXTRALEAN
#endif
#define NOGDICAPMASKS
#define NOWINMESSAGES
#define NOWINSTYLES
#define NOSYSMETRICS
#define NOMENUS
#define NOICONS
#define NOKEYSTATES
#define NOSYSCOMMANDS
#define NORASTEROPS
#define NOSHOWWINDOW
#define OEMRESOURCE
#define NOATOM
#define NOCLIPBOARD
#define NOCOLOR
#define NOCTLMGR
#define NODRAWTEXT
#define NOKERNEL
// #define NONLS <== causes issues with tinygltf
#define NOMEMMGR
#define NOMETAFILE
#define NOMINMAX
#define NOMSG
#define NOOPENFILE
#define NOSCROLL
#define NOSERVICE
#define NOSOUND
#define NOTEXTMETRIC
#define NOWH
#define NOWINOFFSETS
#define NOCOMM
#define NOKANJI
#define NOHELP
#define NOPROFILER
#define NODEFERWINDOWPOS
#define NOMCX
#define NOIME
#include "windows.h"
#endif

// cross-platform directory access
#ifdef _MSC_VER
#include <direct.h>
#define getcwd _getcwd
#define chdir _chdir
#else
#include <unistd.h>
#endif

// imgui
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

// GLFW
#define GLFW_USE_CHDIR 0
#include <glad.h>
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#define GLFW_EXPOSE_NATIVE_WGL
#include <GLFW/glfw3native.h>
#endif

// opengl helpers
#include "opengl.h"

// fatal error reporting (with a pretty window)
#define FATALERROR( fmt, ... ) FatalError( "Error on line %d of %s: " fmt "\n", __LINE__, __FILE__, ##__VA_ARGS__ )
#define FATALERROR_IF( condition, fmt, ... ) do { if ( ( condition ) ) FATALERROR( fmt, ##__VA_ARGS__ ); } while ( 0 )
#define FATALERROR_IN( prefix, errstr, fmt, ... ) FatalError( prefix " returned error '%s' at %s:%d" fmt "\n", errstr, __FILE__, __LINE__, ##__VA_ARGS__ );
#define FATALERROR_IN_CALL( stmt, error_parser, fmt, ... ) do { auto ret = ( stmt ); if ( ret ) FATALERROR_IN( #stmt, error_parser( ret ), fmt, ##__VA_ARGS__ ) } while ( 0 )

// timer
struct Timer
{
	Timer() { reset(); }
	float elapsed() const
	{
		std::chrono::high_resolution_clock::time_point t2 = std::chrono::high_resolution_clock::now();
		std::chrono::duration<double> time_span = std::chrono::duration_cast<std::chrono::duration<double>>(t2 - start);
		return (float)time_span.count();
	}
	void reset() { start = std::chrono::high_resolution_clock::now(); }
	std::chrono::high_resolution_clock::time_point start;
};

// fatal error reporting
void FatalError( const char* fmt, ... );

// global project settings
#include "common.h"

// helper function for conversion of f32 colors to int
inline uint RGBF32_to_RGB8( const float4* v )
{
#ifdef _MSC_VER_
	// based on https://stackoverflow.com/q/29856006
	static __m128 s4 = _mm_set1_ps( 255.0f );
	__m128 a = _mm_load_ps( (const float*)v );
	a = _mm_shuffle_ps( a, a, _MM_SHUFFLE( 3, 0, 1, 2 ) );
	__m128i b = _mm_cvtps_epi32( _mm_mul_ps( a, s4 ) );
	b = _mm_packus_epi32( b, b );
	return _mm_cvtsi128_si32( _mm_packus_epi16( b, b ) );
#else
	uint r = (uint)(255.0f * min( 1.0f, v->x ));
	uint g = (uint)(255.0f * min( 1.0f, v->y ));
	uint b = (uint)(255.0f * min( 1.0f, v->z ));
	return (r << 16) + (g << 8) + b;
#endif
}

// application base class; override only what you need
class TheApp
{
public:
	virtual ~TheApp() = default;
	virtual void Init() {}
	virtual void Tick( float deltaTime ) = 0;
	virtual void UI() {}
	virtual void Shutdown() {}
	virtual void MouseUp( int button ) {}
	virtual void MouseDown( int button ) {}
	virtual void MouseMove( int x, int y ) {}
	virtual void MouseWheel( float y ) {}
	virtual void KeyUp( int key ) {}
	virtual void KeyDown( int key ) {}
	Surface* screen = 0;
};

bool IsKeyDown( const uint key );

// Note: scene.h, camera.h and renderer.h are not included here on purpose:
// they change often, and everything in this file is precompiled.

// EOF