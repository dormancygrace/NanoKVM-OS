#!/usr/bin/env bash
# Exit as git diff --quiet does. Unknown paths are treated as build inputs.
set -euo pipefail
# Markdown such as kvmapp/zeroclaw/instructions.md is part of the app payload.
git diff --quiet "$1" "$2" -- . \
    ':(exclude)docs/**' ':(exclude)docs-site/**' ':(exclude)tests/**' \
    ':(exclude,glob)*.md' ':(exclude,glob)**/README*.md' ':(exclude,glob).github/*.md' \
    ':(exclude).github/assets/**' \
    ':(exclude).github/ISSUE_TEMPLATE/**' ':(exclude).github/PULL_REQUEST_TEMPLATE.md' \
    ':(exclude).github/dependabot.yml' ':(exclude).github/upstream-watch.json' \
    ':(exclude).github/workflows/cache-cleanup.yml' ':(exclude).github/workflows/ci.yml' \
    ':(exclude).github/workflows/codeql.yml' ':(exclude).github/workflows/docs-pages*.yml' \
    ':(exclude).github/workflows/pro-desk-funding.yml' ':(exclude).github/workflows/upstream-watch.yml' \
    ':(exclude).github/actions/build-docs/**'
