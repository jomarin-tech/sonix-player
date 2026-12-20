#!/bin/zsh
# Finder starts Terminal outside the repository.
cd -- "${0:A:h}" || exit 1
exec ./dev watch
