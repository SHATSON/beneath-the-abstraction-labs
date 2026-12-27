/* app_tp.h - the tracepoint provider: two events with typed fields. */
#undef LTTNG_UST_TRACEPOINT_PROVIDER
#define LTTNG_UST_TRACEPOINT_PROVIDER app

#undef LTTNG_UST_TRACEPOINT_INCLUDE
#define LTTNG_UST_TRACEPOINT_INCLUDE "./app_tp.h"

#if !defined(APP_TP_H) || defined(LTTNG_UST_TRACEPOINT_HEADER_MULTI_READ)
#define APP_TP_H
#include <lttng/tracepoint.h>

LTTNG_UST_TRACEPOINT_EVENT(app, request_start,
    LTTNG_UST_TP_ARGS(int, id, const char *, route),
    LTTNG_UST_TP_FIELDS(
        lttng_ust_field_integer(int, id, id)
        lttng_ust_field_string(route, route)))

LTTNG_UST_TRACEPOINT_EVENT(app, request_end,
    LTTNG_UST_TP_ARGS(int, id, int, status, long, bytes),
    LTTNG_UST_TP_FIELDS(
        lttng_ust_field_integer(int, id, id)
        lttng_ust_field_integer(int, status, status)
        lttng_ust_field_integer(long, bytes, bytes)))

#endif
#include <lttng/tracepoint-event.h>
