#!/bin/bash
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
output="$root/BuildOut/Mac"
configuration=${1-Release}

if [[ $# -gt 1 || ( $configuration != Debug && $configuration != Release ) ]]; then
	echo "Usage: $0 [Debug|Release]" >&2
	exit 2
fi

set --
if [[ $configuration == Debug ]]; then
	set -- -arch "$(uname -m)"
fi

xcodebuild -quiet -showBuildTimingSummary -project "$root/Mac/Rainmeter.xcodeproj" \
	-target Rainmeter \
	-configuration "$configuration" \
	"$@" \
	SYMROOT="$output" \
	OBJROOT="$output/Intermediates" \
	build

echo "Built $output/$configuration/Rainmeter.app"
