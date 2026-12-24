# Usage: sh exit_code.sh <program> <arguments…>
output=$("$@" 2>&1)
echo "$output, exit code $?"