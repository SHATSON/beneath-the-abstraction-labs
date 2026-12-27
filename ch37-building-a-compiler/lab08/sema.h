/* sema.h - name resolution and type checking. */
#ifndef SEMA_H
#define SEMA_H
#include "ast.h"
int check_program(Program *p);       /* returns the number of errors; fills in types, vars, locals, strings */
#endif
