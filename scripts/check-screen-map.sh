#!/usr/bin/env bash
# 状態画面（boards/shields/cornix_screen）が持つ表と、ほかの正本の食い違いを見つけて、1 つでもあれば失敗する。
#   1. レイヤー: config/cornix_screen.overlay の layer-names が、config/cornix.keymap のレイヤー（display-name、
#      無ければノード名）と数・名前・順番とも同じか
#   2. 接続先: 表の BLE の項目が、cornix.keymap の host_map の ble-hosts と同じ数で、0 から欠けなく並んでいるか
#   3. 字: 表と screen_text.h に出てくる字が、フォントに入っているか（gen-screen-fonts.sh の流し忘れ）
#
# 使い方: scripts/check-screen-map.sh [--keymap F] [--map F] [--fonts DIR]
#         scripts/check-screen-map.sh --charset     フォントに入れる非 ASCII の字を出す（gen-screen-fonts.sh が使う）
# 要るもの: perl, sha256sum
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
shield=$root/boards/shields/cornix_screen
keymap=$root/config/cornix.keymap
map=$root/config/cornix_screen.overlay
fonts=$shield/src/fonts
text=$shield/src/screen_text.h
charset_only=0

while [ $# -gt 0 ]; do
    case $1 in
    --keymap) keymap=$2; shift 2 ;;
    --map) map=$2; shift 2 ;;
    --fonts) fonts=$2; shift 2 ;;
    --charset) charset_only=1; shift ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done

# コメントを除いた表と screen_text.h の文字列リテラルから、非 ASCII の字を集める。
needed_chars() {
    perl -CSDA -e '
        use strict; use warnings; use utf8;
        my %seen;
        for my $file (@ARGV) {
            open(my $fh, "<:encoding(UTF-8)", $file) or die "$file: $!";
            local $/; my $s = <$fh>;
            $s =~ s{/\*.*?\*/}{}gs;
            $s =~ s{//[^\n"]*(?=\n)}{}g;
            while ($s =~ /"((?:[^"\\]|\\.)*)"/g) {
                $seen{$_} = 1 for grep { ord($_) > 0x7e } split //, $1;
            }
        }
        print join("", sort keys %seen);
    ' "$map" "$text"
}

if [ "$charset_only" = 1 ]; then
    needed_chars
    exit 0
fi

fail=0
say() { echo "check-screen-map: $*" >&2; fail=1; }

# ---- 1 and 2: keymap against the table ----
perl -CSDA - "$keymap" "$map" <<'PERL' || fail=1
use strict; use warnings; use utf8;

sub slurp { open(my $fh, "<:encoding(UTF-8)", $_[0]) or die "$_[0]: $!\n"; local $/; my $s = <$fh>; return $s; }
sub strip { my $s = shift; $s =~ s{/\*.*?\*/}{}gs; $s =~ s{(?<!:)//[^\n]*}{}g; return $s; }

# Children of the node whose body starts at $from (just after its "{"): [name, body] in order.
sub children {
    my ($s, $from) = @_;
    my @out; my $depth = 1; my $start = $from; my ($name, $bstart);
    for (my $i = $from; $i < length $s; $i++) {
        my $c = substr($s, $i, 1);
        if ($c eq '{') {
            if ($depth == 1) {
                my $head = substr($s, $start, $i - $start);
                ($name) = $head =~ /([\w@,.+-]+)\s*$/;
                $bstart = $i + 1;
            }
            $depth++;
        } elsif ($c eq '}') {
            $depth--;
            return @out if $depth == 0;
            push @out, [$name // "?", substr($s, $bstart, $i - $bstart)] if $depth == 1;
            $start = $i + 1;
        } elsif ($c eq ';' && $depth == 1) {
            $start = $i + 1;
        }
    }
    die "unbalanced braces\n";
}

# the body start of the node that contains $pos
sub enclosing_open {
    my ($s, $pos) = @_;
    my $depth = 0;
    for (my $i = $pos - 1; $i >= 0; $i--) {
        my $c = substr($s, $i, 1);
        if ($c eq '}') { $depth++ }
        elsif ($c eq '{') { return $i + 1 if $depth == 0; $depth--; }
    }
    die "no enclosing node\n";
}

my ($keymap_file, $map_file) = @ARGV;
my $km = strip(slurp($keymap_file));
my $mp = strip(slurp($map_file));
my $bad = 0;
sub complain { print STDERR "check-screen-map: @_\n"; $bad = 1; }

# layers of the keymap
$km =~ /compatible\s*=\s*"zmk,keymap"\s*;/g or die "$keymap_file: no zmk,keymap node\n";
my @layers;
for my $child (children($km, enclosing_open($km, $-[0]))) {
    my ($name, $body) = @$child;
    next unless $body =~ /\bbindings\s*=/;
    my ($dn) = $body =~ /\bdisplay-name\s*=\s*"([^"]*)"/;
    push @layers, $dn // $name;
}

# host_map
pos($km) = 0;
my $ble_hosts = 0;
if ($km =~ /compatible\s*=\s*"cornix,host-map"\s*;/g) {
    my $from = enclosing_open($km, $-[0]);
    my $rest = substr($km, $from);
    if ($rest =~ /\bble-hosts\s*=\s*([^;]*);/) {
        my $v = $1;
        $ble_hosts++ while $v =~ /<[^>]*>/g;
    }
} else {
    complain("$keymap_file: no cornix,host-map node");
}

# the table
$mp =~ /compatible\s*=\s*"cornix,screen-map"\s*;/g or die "$map_file: no cornix,screen-map node\n";
my $mfrom = enclosing_open($mp, $-[0]);
my $mbody = substr($mp, $mfrom);
my @names;
if ($mbody =~ /\blayer-names\s*=\s*((?:"[^"]*"\s*,?\s*)+);/) {
    my $v = $1; push @names, $1 while $v =~ /"([^"]*)"/g;
} else {
    complain("$map_file: layer-names is missing");
}
my @profiles; my $usb = 0;
for my $child (children($mp, $mfrom)) {
    my ($name, $body) = @$child;
    if ($body =~ /\bble-profile\s*=\s*<\s*(\d+)\s*>/) { push @profiles, $1 }
    elsif ($body =~ /\busb\s*;/) { $usb++ }
    else { complain("screen map: node $name is neither usb nor ble-profile") }
}

if (@names != @layers) {
    complain(sprintf("keymap has %d layers (%s) but layer-names has %d (%s)",
                     scalar @layers, join(", ", @layers), scalar @names, join(", ", @names)));
} else {
    for my $i (0 .. $#layers) {
        complain("layer $i is \"$layers[$i]\" in the keymap but \"$names[$i]\" in layer-names") if $layers[$i] ne $names[$i];
    }
}
complain("screen map needs exactly one usb entry, has $usb") if $usb != 1;
my @sorted = sort { $a <=> $b } @profiles;
complain(sprintf("host_map has %d ble-hosts but the screen map has %d BLE entries (%s)",
                 $ble_hosts, scalar @profiles, join(",", @sorted))) if @profiles != $ble_hosts;
for my $i (0 .. $#sorted) {
    if ($sorted[$i] != $i) { complain("BLE entries must be numbered 0,1,2... without gaps or repeats (got " . join(",", @sorted) . ")"); last }
}
exit $bad;
PERL

# ---- 3: characters against the fonts ----
charset=$fonts/charset.txt
if [ ! -f "$charset" ]; then
    say "$charset is missing: run scripts/gen-screen-fonts.sh"
else
    have=$(perl -CSDA -e 'local $/; open(my $f, "<:encoding(UTF-8)", $ARGV[0]) or die; print <$f>' "$charset")
    missing=$(NEEDED=$(needed_chars) HAVE=$have perl -CSDA -Mutf8 -e '
        my ($h, $n) = ($ENV{HAVE}, $ENV{NEEDED});
        utf8::decode($h); utf8::decode($n);
        my %have = map { $_ => 1 } split //, $h;
        print join("", grep { !$have{$_} } split //, $n);')
    if [ -n "$missing" ]; then
        say "the fonts have no glyph for: $missing (add it, then run scripts/gen-screen-fonts.sh)"
    fi
    sum=$(sha256sum "$charset" | cut -d' ' -f1)
    ladder=$fonts/ladder.h
    if [ ! -f "$ladder" ]; then
        say "$ladder is missing: run scripts/gen-screen-fonts.sh"
    else
        for px in $(grep -oE 'X\([0-9]+\)' "$ladder" | tr -dc '0-9\n'); do
            f=$fonts/cornix_font_$px.c
            if [ ! -f "$f" ]; then
                say "$f is missing: run scripts/gen-screen-fonts.sh"
            elif ! grep -q "charset-sha256: $sum" "$f"; then
                say "$f was made from another charset: run scripts/gen-screen-fonts.sh"
            fi
        done
    fi
fi

exit $fail
