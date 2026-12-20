#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Protects release tags of Zesseth/Sahkonseuranta.
#
# Release tags match v* (see RELEASE.md). With a tag protection rule in
# place, only admins can create, update or delete matching tags, so an
# external contributor cannot cut or overwrite a release.
#
#   bash scripts/protect-tags.sh

set -euo pipefail

gh api -X POST repos/Zesseth/Sahkonseuranta/tags/protection \
  -f pattern='v*'

echo "tag protection enabled for v*."
