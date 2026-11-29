# Keyboard smoke test of the shipped (non-debug) ROM. From msx/.
set f [open build/lineboy.noi r]
set symbols [read $f]
close $f
if {[string match {*_qa_command*} $symbols]} {error "debug symbols in release"}
foreach line [split $symbols \n] {
    if {[regexp {^DEF _(\w+) (0x[0-9a-fA-F]+)$} $line -> n a]} {set addr($n) $a}
}
set throttle on
set maxframeskip 0
set scanline 0
set blur 0
file mkdir build/shots
proc check {value label} {
    if {!$value} {puts stderr "FAIL $label"; exit}
}
proc byte {n} {global addr; debug read memory $addr($n)}
proc word {n} {global addr; expr {[byte $n] | ([debug read memory [expr {$addr($n)+1}]]<<8)}}
after time 7 {
    check [expr {[byte state] == 0 && [vdpreg 0] == 6 && ([vdpreg 9] & 128)}] "release title and VDP"
    screenshot build/shots/00-title.png
    keymatrixdown 8 1
}
after time 7.18 {keymatrixup 8 1}
after time 8.2 {
    check [expr {[byte state] == 1 && [byte world] == 0 && [byte song] == 1}] "release started"
    keymatrixdown 8 128
}
after time 9.1 {
    keymatrixup 8 128
    check [expr {[word px] > 160*16 && [word camera] > 0}] "release scrolling"
    puts stderr "PASS release title/start/movement, R26=[vdpreg 26] R27=[vdpreg 27]"
    exit
}
