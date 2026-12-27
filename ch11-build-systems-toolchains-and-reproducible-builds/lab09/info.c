/* info.c - the classic source of irreproducibility */
const char *build_info(void) { return "built on " __DATE__ " at " __TIME__ " in " __FILE__; }
