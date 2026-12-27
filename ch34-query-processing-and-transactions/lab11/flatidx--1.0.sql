-- flatidx--1.0.sql
\echo Use "CREATE EXTENSION flatidx" to load this file. \quit

CREATE FUNCTION flatidx_handler(internal) RETURNS index_am_handler
AS 'MODULE_PATHNAME' LANGUAGE C;

CREATE ACCESS METHOD flat TYPE INDEX HANDLER flatidx_handler;

-- strategy 1 is equality; the scan calls the operator's function on every entry
CREATE OPERATOR CLASS int4_flat_ops DEFAULT FOR TYPE int4 USING flat AS OPERATOR 1 = (int4, int4);
CREATE OPERATOR CLASS text_flat_ops DEFAULT FOR TYPE text USING flat AS OPERATOR 1 = (text, text);

CREATE FUNCTION flat_stats(index regclass, OUT pages int, OUT tuples bigint, OUT free_bytes bigint)
AS 'MODULE_PATHNAME' LANGUAGE C STRICT;
