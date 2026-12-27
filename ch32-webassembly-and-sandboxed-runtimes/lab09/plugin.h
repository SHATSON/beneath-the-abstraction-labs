/* plugin.h - the contract between the host and its plugins. */
#define PLUGIN_ABI 1
struct plugin {
    int abi;                                   /* must equal PLUGIN_ABI */
    const char *name;
    long (*apply)(long);
};
/* Every plugin exports one symbol with this name: */
#define PLUGIN_ENTRY "plugin_info"
/* Exported by the host, callable from plugins: */
void host_log(const char *msg);
