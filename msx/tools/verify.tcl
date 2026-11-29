# Run inside openMSX, from msx/. TEST ROM only; screenshots use current output.
set symbols [open build/lineboy-debug.noi r]
foreach line [split [read $symbols] \n] {
    if {[regexp {^DEF _(\w+) (0x[0-9a-fA-F]+)$} $line -> sym address]} {
        set addr($sym) $address
    }
}
close $symbols
file mkdir build/shots
set throttle on
set minframeskip 0
set maxframeskip 0
set scanline 0
set blur 0

proc get8 {sym} { global addr; debug read memory $addr($sym) }
proc get16 {sym} {
    global addr
    expr {[debug read memory $addr($sym)] | ([debug read memory [expr {$addr($sym)+1}]] << 8)}
}
proc act {n} { global addr; debug write memory $addr(qa_command) $n }
proc expect {test message} {
    if {![uplevel 1 [list expr $test]]} { error $message }
}
proc later {delay script} { after time $delay [list checked $script] }
proc checked {script} {
    if {[catch {uplevel #0 $script} message]} {
        puts stderr "FAIL $message (state=[get8 state], world=[get8 world], x=[expr {[get16 px]/16}], boss=[get8 boss_hp], song=[get8 song])"
        catch {record stop}
        exit
    }
}
proc photo {name} { screenshot build/shots/$name.png }
proc space {next} {
    keymatrixdown 8 1
    later 0.18 {keymatrixup 8 1}
    later 0.95 $next
}
proc title {} {
    expect {[get8 state] == 0 && [get8 song] == 0} "title state"
    expect {[vdpreg 0] == 6 && ([vdpreg 9] & 128)} "SCREEN 5 212 lines"
    expect {[debug read {PSG regs} 8] > 0 || [debug read {PSG regs} 9] > 0} "title audio"
    photo 00-title
    record start -audioonly build/lineboy-test.wav
    later 0.75 {space initial}
}
proc initial {} {
    expect {[get8 state] == 1 && [get8 world] == 0 && [get8 song] == 1} "Forest start"
    set ::before_x [get16 px]
    set ::before_frames [get16 play_frames]
    set ::before_drops [get16 dropped]
    set ::before_draws [get16 render_frames]
    keymatrixdown 8 128
    later 0.9 movement
}
proc movement {} {
    keymatrixup 8 128
    expect {[get16 px] > $::before_x + 100*16 && [get16 camera] > 0} "right input and camera"
    puts stderr "SCROLL frames=[expr {[get16 play_frames]-$::before_frames}] skipped=[expr {[get16 dropped]-$::before_drops}] draw=[expr {[get16 render_frames]-$::before_draws}] R26=[vdpreg 26] R27=[vdpreg 27]"
    later 0.24 arm_jump
}
proc arm_jump {} {
    set ::before_y [get16 py]
    keymatrixdown 8 1
    later 0.13 jumped
}
proc jumped {} {
    keymatrixup 8 1
    expect {[get16 py] < $::before_y - 16 && [get8 effect_id] == 1} "jump and jump sound"
    later 0.35 stage_view
}
proc stage_view {} {
    set w [get8 world]
    expect {[get8 state] == 1 && [get8 song] == 1} "stage music"
    photo [format "%02d-world" [expr {$w+1}]]
    act 1
    later 0.6 battle
}
proc battle {} {
    set w [get8 world]
    expect {[get8 boss_on] && [get8 boss_hp] == 3 && [get8 song] == 2} "boss appeared and score switched"
    puts stderr "BOSS_PSG [binary encode hex [debug read_block {PSG regs} 0 11]]"
    photo [format "%02d-boss" [expr {$w+1}]]
    act 3
    later 0.85 blocked_gate
}
proc blocked_gate {} {
    expect {[get8 state] == 1 && [get8 boss_hp] == 3} "goal blocked while boss alive"
    hit 3
}
proc hit {prev} {
    expect {[get8 boss_hp] == $prev} "boss HP before stomp"
    act 2
    later 0.05 [list hit_done $prev 25]
}
proc hit_done {prev attempts} {
    set next [expr {$prev-1}]
    if {$attempts > 0 && ([get8 boss_hp] != $next || [get8 effect_id] != 4)} {
        later 0.04 [list hit_done $prev [expr {$attempts-1}]]
        return
    }
    expect {[get8 boss_hp] == $next} "stomp deducted one HP (expected $next, command=[get8 qa_command])"
    expect {[get8 effect_id] == 4 && [debug read {PSG regs} 10] > 0} "stomp SFX mixes on C"
    if {$next} {
        expect {[get8 song] == 2} "boss song continued under SFX"
        later 0.18 [list hit $next]
    } else {
        expect {[get8 song] == 1} "stage score restored after boss"
        act 3
        later 1.25 clear
    }
}
proc clear {} {
    set w [get8 world]
    expect {[get8 state] == 3 && [get8 song] == 3} "clear state and jingle"
    puts stderr "CLEAR world=$w score=[get16 score] total=[get16 total]"
    if {$w < 4} {
        later 0.48 {space stage_view}
    } else {
        photo 06-all-clear
        later 0.48 {space title_again}
    }
}
proc title_again {} {
    expect {[get8 state] == 0 && [get8 world] == 0 && [get8 song] == 0} "title after fifth world"
    space over_setup
}
proc over_setup {} {
    act 1
    later 0.55 {act 4; later 0.85 over}
}
proc over {} {
    expect {[get8 state] == 2 && [get8 song] == 4} "side contact game over and jingle"
    photo 07-game-over
    record stop
    puts stderr "PASS all five worlds, gate, audio, game over"
    exit
}
later 7 title
