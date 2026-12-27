void luaV_execute (lua_State *L, CallInfo *ci) {
  ...
#if LUA_USE_JUMPTABLE
#include "ljumptab.h"
#endif
 startfunc:
  trap = L->hookmask;
 returning:  /* trap already set */
  cl = clLvalue(s2v(ci->func.p));
  k = cl->p->k;
  pc = ci->u.l.savedpc;
  ...
  base = ci->func.p + 1;
  /* main loop of interpreter */
  for (;;) {
    Instruction i;  /* instruction being executed */
    vmfetch();
    ...
    vmdispatch (GET_OPCODE(i)) {

#define vmfetch()	{ \
  if (l_unlikely(trap)) {  /* stack reallocation or hooks? */ \
    trap = luaG_traceexec(L, pc);  /* handle hooks */ \
    updatebase(ci);  /* correct stack */ \
  } \
  i = *(pc++); \
}

/* ljumptab.h */
#define vmdispatch(x)     goto *disptab[x];
#define vmcase(l)     L_##l:
#define vmbreak		vmfetch(); vmdispatch(GET_OPCODE(i));
