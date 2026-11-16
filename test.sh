#!/bin/sh
# Assumes ABC + Thai (Kedmanee) are the enabled input sources.
bin=${1:-build/Typoo.app/Contents/MacOS/Typoo}
fail=0
check() {
  got=$("$bin" --convert "$1")
  if [ "$got" = "$2" ]; then echo "ok   $1 -> $got"; else echo "FAIL $1 -> $got (want $2)"; fail=1; fi
}
check 'l;ylfu' 'สวัสดี'          # Eng keys -> Thai
check 'สวัสดี' 'l;ylfu'          # Thai -> Eng keys (tone marks/vowels as separate scalars)
check 'hello world' '้ำสสน ไนพสก' # space kept
check 'Hello' '็ำสสน'             # shifted key
check '   ' '   '                 # nothing to decide -> unchanged
check "ณ ฟท เนรืเ ะน [k'0kd" 'I am going to บางจาก'   # mixed: each chunk flips on its own
check 'I am going to บางจาก' "ณ ฟท เนรืเ ะน [k'0kd"   # and back
exit $fail
