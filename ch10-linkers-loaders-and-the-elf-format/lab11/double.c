/* double.c */
#include "plugin.h"
static long apply(long x) { host_log("doubling"); return 2 * x; }
const struct plugin plugin_info = { PLUGIN_ABI, "double", apply };

/* broken.c */
#include "plugin.h"
long missing_function(long);                                     /* nobody defines this */
static long apply(long x) { return missing_function(x); }
const struct plugin plugin_info = { PLUGIN_ABI, "broken", apply };
