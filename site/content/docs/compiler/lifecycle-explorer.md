---
title: Lifecycle explorer
description: Formal JSON schema for --dump-lifetime=json.
navigation:
  title: Lifecycle explorer
---

# Lifecycle explorer

`zlang <source> --dump-lifetime=json` emits a stable machine-readable ownership plan. The JSON is a
diagnostic view of the same plan consumed by the emitter. It does not allocate or execute the
program.

## Top-level object

```json
{
  "owners": [],
  "releases": [],
  "summaries": [],
  "specializations": [],
  "cfg": {}
}
```

All IDs are stable within one compilation. Owner indices are zero-based positions in `owners`;
`id` is a stable positive owner identifier. Block and value IDs refer to the ownership CFG and the
source value that created the owner.

## Schema

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "type": "object",
  "required": ["owners", "releases", "summaries", "specializations", "cfg"],
  "properties": {
    "owners": {
      "type": "array",
      "items": {
        "type": "object",
        "required": ["id", "name", "field", "function", "scope", "mask", "transferred",
                     "element_heap", "domain", "native"],
        "properties": {
          "id": {"type": "integer", "minimum": 1},
          "name": {"type": "string"},
          "field": {"type": "string"},
          "function": {"type": "string"},
          "scope": {"type": "array", "items": {"type": "integer"}, "minItems": 2, "maxItems": 2},
          "mask": {"type": "integer", "minimum": 0},
          "transferred": {"type": "integer", "enum": [0, 1]},
          "element_heap": {"type": "integer", "enum": [0, 1]},
          "domain": {"type": "integer", "enum": [0, 1, 2, 3, 4]},
          "native": {"type": "integer", "enum": [0, 1]}
        }
      }
    },
    "releases": {
      "type": "array",
      "items": {
        "type": "object",
        "required": ["owner", "line", "fallthrough", "mask", "block", "value"],
        "properties": {
          "owner": {"type": "integer", "minimum": 0},
          "line": {"type": "integer", "minimum": 1},
          "fallthrough": {"type": "integer", "enum": [0, 1]},
          "mask": {"type": "integer", "minimum": 0},
          "block": {"type": "integer", "minimum": 1},
          "value": {"type": "integer", "minimum": 1}
        }
      }
    },
    "summaries": {
      "type": "array",
      "items": {
        "type": "object",
        "required": ["function", "mask", "consumed", "returned", "borrowed", "native_escape",
                     "valid"],
        "properties": {
          "function": {"type": "string"},
          "mask": {"type": "integer", "minimum": 0},
          "consumed": {"type": "integer", "minimum": 0},
          "returned": {"type": "integer", "minimum": 0},
          "borrowed": {"type": "integer", "minimum": 0},
          "native_escape": {"type": "integer", "enum": [0, 1]},
          "valid": {"type": "integer", "enum": [0, 1]}
        }
      }
    },
    "specializations": {
      "type": "array",
      "items": {
        "type": "object",
        "required": ["function", "mask", "type", "outer", "element", "rank", "extents",
                     "category", "line", "key"],
        "properties": {
          "function": {"type": "string"},
          "mask": {"type": "integer", "minimum": 0},
          "type": {"type": "string"},
          "outer": {"type": "integer", "minimum": 0},
          "element": {"type": "integer", "minimum": 0},
          "rank": {"type": "integer", "minimum": 0},
          "extents": {"type": "array", "items": {"type": "integer"}},
          "category": {"type": "integer", "minimum": 0},
          "line": {"type": "integer", "minimum": 1},
          "key": {"type": "string"}
        }
      }
    },
    "cfg": {
      "type": "object",
      "required": ["nodes", "edges", "postdominators", "exits"],
      "properties": {
        "nodes": {"type": "integer", "minimum": 0},
        "edges": {"type": "integer", "minimum": 0},
        "postdominators": {"type": "integer", "minimum": 0},
        "exits": {"type": "integer", "minimum": 0}
      }
    }
  }
}
```

## Domains

`domain` is the ownership execution domain:

| Value | Domain | Meaning |
| --- | --- | --- |
| `0` | main | synchronous caller-owned execution |
| `1` | spawned | `spawn` target |
| `2` | native | native bridge transfer |
| `3` | executor | task posted to an executor |
| `4` | strand | task posted to a strand |

A borrowed owner in `main` cannot cross into `spawned`, `executor` or `strand` without `move`; the
compiler emits `ZLANG3016`.

## Release points

The CFG is the sole author of release actions. A release appears at a reachable exit, at a nested
scope end, or at a common dominating statement when no owner use follows that statement. A release
that dominates every exit suppresses the leak check for those exits. The emitter reads only this
plan.

## Diagnostics

Ownership and lifecycle failures use stable codes `ZLANG3014`–`ZLANG3023`. The full list and exact
messages are in [Diagnostics](/docs/specification/diagnostics).

## See also

- [Heap lifecycle](/docs/compiler/heap-lifecycle)
- [Architecture decisions](/docs/compiler/architecture-decisions)
