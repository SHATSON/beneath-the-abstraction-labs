# Makefile - build flatidx with PGXS against the installed PostgreSQL
MODULE_big = flatidx
OBJS = flatidx.o
EXTENSION = flatidx
DATA = flatidx--1.0.sql
PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)
