#include <psp2/io/stat.h>
#include "q_shared.h"
#include "qcommon.h"
#include "snd_public.h"

unsigned int _newlib_heap_size_user = 192 * 1024 * 1024;
unsigned int _newlib_stack_size = 2 * 1024 * 1024;
extern void Vita_OpenLog( void );

int main( void ) {
	static char startup[1024] =
		"+set r_mode -1 +set r_primitives 2 +set r_smp 0 +set r_supersample 1 "
		"+set r_ignoreGLErrors 1 +set com_maxfps 30 +set com_introplayed 1";
	Vita_OpenLog();
	Sys_Print( "VITA: entered main\n" );
	SceIoStat stat;
	int smoke = sceIoGetstat( "app0:boot-test", &stat ) == 0;
	Loc_Init();
	Sys_Print( "VITA: Com_Init\n" );
	Com_Init( startup );
	Sys_Print( "VITA: S_Init\n" );
	S_Init( qtrue );
	for ( unsigned frame = 1; ; ++frame ) {
		Com_Frame();
		if ( frame == 1 )
			Sys_Print( "VITA: first Com_Frame returned\n" );
		if ( smoke && frame == 12 ) {
			S_Shutdown( qtrue );
			Sys_Print( "VITA: 12 frames complete\n" );
			Sys_Quit();
		}
	}
}
