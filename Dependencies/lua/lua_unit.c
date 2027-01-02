/*
** The whole of Lua as one unit, as the onelua.c of its own authors has it. The machine that runs scripts reads a field of
** a table, makes a value or calls a function through other files of Lua all the time: the compiler sees them together
** here, and lays what is small in place. Scripts take about a tenth less time for it.
** Every file of src is included, but ltests.c, which is for those who work on Lua itself: a new one has to be added here.
*/

#define LUA_CORE
#define LUA_LIB
#define ltable_c
#define lvm_c

#include "lprefix.h"
#include "luaconf.h"

/*
** Where a string is in a table follows from this number, and so does the order that pairs goes over them in. Lua draws one
** for each process, from the clock and from addresses: the same scripts would not do quite the same in two runs of a game.
*/
#define luai_makeseed(L)	((void)(L), 0u)

/* What the files of Lua share is for this unit alone */
#undef LUAI_FUNC
#undef LUAI_DDEC
#undef LUAI_DDEF
#define LUAI_FUNC	static
#define LUAI_DDEC(def)	/* empty */
#define LUAI_DDEF	static

/* The core */
#include "src/lzio.c"
#include "src/lctype.c"
#include "src/lopcodes.c"
#include "src/lmem.c"
#include "src/lundump.c"
#include "src/ldump.c"
#include "src/lstate.c"
#include "src/lgc.c"
#include "src/llex.c"
#include "src/lcode.c"
#include "src/lparser.c"
#include "src/ldebug.c"
#include "src/lfunc.c"
#include "src/lobject.c"
#include "src/ltm.c"
#include "src/lstring.c"
#include "src/ltable.c"
#include "src/ldo.c"
#include "src/lvm.c"
#include "src/lapi.c"

/* The libraries */
#include "src/lauxlib.c"
#include "src/lbaselib.c"
#include "src/lcorolib.c"
#include "src/ldblib.c"
#include "src/liolib.c"
#include "src/lmathlib.c"
#include "src/loadlib.c"
#include "src/loslib.c"
#include "src/lstrlib.c"
#include "src/ltablib.c"
#include "src/lutf8lib.c"
#include "src/linit.c"
