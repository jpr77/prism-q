#!/usr/bin/env bash
# Clona JUCE en third_party/JUCE en el tag fijado y aborta si el commit no es el esperado
# (un tag puede moverse; el SHA no). Variables: JUCE_TAG, JUCE_SHA.
set -euo pipefail
: "${JUCE_TAG:?}" "${JUCE_SHA:?}"
if [ ! -f third_party/JUCE/CMakeLists.txt ]; then
  git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$JUCE_TAG" \
    https://github.com/juce-framework/JUCE.git third_party/JUCE
fi
got=$(git -C third_party/JUCE rev-parse HEAD)
if [ "$got" != "$JUCE_SHA" ]; then
  echo "::error::JUCE $JUCE_TAG apunta a $got, se esperaba $JUCE_SHA"
  exit 1
fi
echo "JUCE $JUCE_TAG verificado ($got)"
