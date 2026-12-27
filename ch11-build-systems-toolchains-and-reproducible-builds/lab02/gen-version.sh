#!/bin/sh
# gen-version.sh - write version.h (slowly, like a real generator that runs git, etc.)
sleep 1
echo "#define GIT_DESCRIBE \"v1.4.2-17-gabc1234\"" > version.h
