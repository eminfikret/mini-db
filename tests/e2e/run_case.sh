# Usage: sh run_case.sh <program> <case> <folder for the database file>
program=$1
name=$2
database=$3/$name.db

rm -f "$database"
{
    "$program" "$database" < "$name.in"
    if [ -f "$name.reopen.in" ]; then
        "$program" "$database" < "$name.reopen.in"
    fi
} | diff - "$name.expected"