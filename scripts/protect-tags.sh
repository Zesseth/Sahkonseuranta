#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Protects release tags of Zesseth/Sahkonseuranta.
#
# Release tags match v* (see RELEASE.md). The ruleset below blocks
# creation, update and deletion of matching tags for everyone except
# repository admins (bypass), so an external contributor cannot cut or
# overwrite a release tag.
#
#   bash scripts/protect-tags.sh

set -euo pipefail

owner=$(gh api repos/Zesseth/Sahkonseuranta --jq .owner.login)
owner_id=$(gh api "users/$owner" --jq .id)

gh api -X POST repos/Zesseth/Sahkonseuranta/rulesets --input - << JSON
{
  "name": "Protect release tags v*",
  "target": "tag",
  "enforcement": "active",
  "bypass_actors": [
    {
      "actor_id": $owner_id,
      "actor_type": "User",
      "bypass_mode": "always"
    }
  ],
  "conditions": {
    "ref_name": {
      "include": ["refs/tags/v*"],
      "exclude": []
    }
  },
  "rules": [
    { "type": "creation" },
    { "type": "update" },
    { "type": "deletion" }
  ]
}
JSON

echo "tag protection enabled for v*."
