#!/bin/sh
set -u

if [ "$#" -ne 1 ]; then
    printf 'usage: sh %s export.ndjson\n' "$0" >&2
    exit 3
fi

input=$1
checker=${AYU_BINARY:-${SCOPECHECK_BINARY:-"$(dirname -- "$0")/ayu"}}
exec "$checker" --legacy-inductives --retry-iterative-declaration \
    --wide-caches --wide-cache-bits=20 --cache-failed-equalities --work-budget=8000000 \
    --infer-cache-bits=16 --universe-cache-bits=16 \
    --gmp-nat --native-nat-division --retry-binary-inputs --retry-held-arithmetic \
    --retry-iterative-typing --proof-retry-work=16000000 --checked-conversion-inference \
    --project-before-beta --cache-eta-context-failures --early-proof-comparison \
    --spine-work=4096 --soft-spine-limit --stop-expired-whnf \
    --share-comparison-binders --bidirectional-binders \
    --batch-infer-application --batch-open-after=64 --batch-call-bits=16 \
    --batch-binders --batch-checked-application \
    --proof-aware-k --retry-extended-lazy-delta --guard-level-cases \
    --prefer-proof-conversion --prioritize-retries --close-cache --scoped-retry-work=24000000 \
    --track-eta-dependencies --stable-eta-contexts --retry-scoped-input-typing \
    --reject-disjoint-constructors --retry-eta-expansion --retry-suspended-spines "$input"
