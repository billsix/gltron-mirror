#!/usr/bin/env bash
# The survey this task read: the naming and scope rules leads for C, C++ and bash,
# third_party/, nebu/audio/ (replaced by the SDL3_mixer port) and the
# entrypoint/ scripts (done in the 2026-11-26 fleet pass) left out. The survey
# tool is tasks/reference/survey_names_and_scope.py in
# github.com/billsix/runClaudeInContainer, at ~/.claude/reference/ in its sandbox.
python3 ~/.claude/reference/survey_names_and_scope.py \
  --exclude 'elpa/|third_party|^nebu/audio/|^tasks/|^entrypoint/'
