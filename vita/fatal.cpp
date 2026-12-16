// SPDX-License-Identifier: GPL-2.0-only
#include <exception>
#include <new>

extern "C" void Sys_Error( const char *, ... ) __attribute__((noreturn));

extern "C" void Vita_InstallFatalHandlers() {
	std::set_new_handler( [] { Sys_Error( "operator new: out of memory" ); } );
	std::set_terminate( [] { Sys_Error( "std::terminate" ); } );
}

// Normal engine shutdown uses sceKernelExitProcess, never the CRT.
extern "C" void __wrap_abort() {
	Sys_Error( "abort caller=%p", __builtin_return_address( 0 ) );
}

extern "C" void __wrap_exit( int status ) {
	Sys_Error( "exit(%d) caller=%p", status, __builtin_return_address( 0 ) );
}

extern "C" void __wrap__exit( int status ) {
	Sys_Error( "_exit(%d) caller=%p", status, __builtin_return_address( 0 ) );
}

extern "C" void __wrap___assert_func( const char *file, int line, const char *func, const char *expr ) {
	Sys_Error( "assert %s:%d %s: %s", file, line, func ? func : "?", expr );
}
