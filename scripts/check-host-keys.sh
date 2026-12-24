#!/usr/bin/env bash
# config/cornix.keymap に、接続先で出し分ける対象のキー（OS で変わる修飾キー・画面写真・Home/End と、
# US/JIS で変わる記号）が、出し分けの無い生の &kp などで書かれていないか調べる。
# 見つけたら行を示して失敗する。出し分けの定義は config/includes/host_keys.dtsi にあり、そこは対象外。
# Shift は対象外（接続先で変わらない）。
#
# 使い方: scripts/check-host-keys.sh [keymap]
# 要るもの: perl
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
keymap=${1:-$root/config/cornix.keymap}

perl - "$keymap" <<'PERL'
use strict;
use warnings;

# 置き換え先 => 同じキーを指す別名（ZMK の dt-bindings/zmk/keys.h から、展開結果が同じものを集めた）
my %alias = (
    hk_ctrl   => [qw(LCTRL LCTL LEFT_CONTROL)],
    hk_lgui   => [qw(LGUI LEFT_GUI LEFT_WIN LWIN LEFT_COMMAND LCMD LEFT_META LMETA)],
    hk_rgui   => [qw(RGUI RIGHT_GUI RIGHT_WIN RWIN RIGHT_COMMAND RCMD RIGHT_META RMETA)],
    hk_lalt   => [qw(LALT LEFT_ALT)],
    hk_ralt   => [qw(RALT RIGHT_ALT)],
    hk_home   => [qw(HOME)],
    hk_end    => [qw(END)],
    hk_dquote => [qw(DQT DOUBLE_QUOTES)],
    hk_amps   => [qw(AMPS AMPERSAND)],
    hk_apos   => [qw(SQT SINGLE_QUOTE APOS APOSTROPHE QUOT)],
    hk_lpar   => [qw(LPAR LPRN LEFT_PARENTHESIS)],
    hk_rpar   => [qw(RPAR RPRN RIGHT_PARENTHESIS)],
    hk_equal  => [qw(EQUAL EQL)],
    hk_caret  => [qw(CARET CRRT)],
    hk_tilde  => [qw(TILDE TILD)],
    hk_star   => [qw(ASTERISK ASTRK STAR)],
    hk_at     => [qw(AT AT_SIGN ATSN)],
    hk_grave  => [qw(GRAVE GRAV)],
    hk_lbkt   => [qw(LBKT LEFT_BRACKET)],
    hk_lbrc   => [qw(LBRC LCUR LEFT_BRACE)],
    hk_rbkt   => [qw(RBKT RIGHT_BRACKET)],
    hk_rbrc   => [qw(RBRC RCUR RIGHT_BRACE)],
    hk_bslh   => [qw(BSLH BACKSLASH)],
    hk_under  => [qw(UNDER UNDERSCORE)],
    hk_pipe   => [qw(PIPE)],
    hk_plus   => [qw(PLUS)],
    hk_colon  => [qw(COLN COLON)],
    hk_semi   => [qw(SCLN SEMI SEMICOLON)],
    hk_minus  => [qw(MINUS)],
);
my %use;    # 別名 => 置き換え先
for my $to (keys %alias) { $use{$_} = $to for @{ $alias{$to} } }

my $file = shift;
open my $fh, '<', $file or die "$file を開けない: $!\n";
my $text = do { local $/; <$fh> };
close $fh;

# コメントを消す。行番号がずれないよう、消す範囲の改行は残す。
$text =~ s{/\*(.*?)\*/}{ my $c = $1; $c =~ s/[^\n]//g; $c }gse;
$text =~ s{//[^\n]*}{}g;

my @lines = split /\n/, $text, -1;
my $bad = 0;
for my $i (0 .. $#lines) {
    my $line = $lines[$i];
    # 出し分けの無い画面写真マクロ
    if ($line =~ /&printscreen_win\b/) {
        printf "%s:%d: &printscreen_win は OS で出し分けない。&hk_print を使う\n    %s\n", $file, $i + 1, $line;
        $bad++;
    }
    next unless $line =~ /&/;
    my $rest = $line;
    $rest =~ s/^[^&]*//;    # 最初の & より前（定義の右辺など）は見ない
    my %seen;
    while ($rest =~ /\b([A-Z][A-Z0-9_]*)\b/g) {
        my $w = $1;
        next unless exists $use{$w} && !$seen{$w}++;
        printf "%s:%d: %s は接続先で出し分ける。&%s を使う\n    %s\n", $file, $i + 1, $w, $use{$w}, $line;
        $bad++;
    }
}
if ($bad) {
    print STDERR "check-host-keys: $bad 件。config/includes/host_keys.dtsi の hk_* を使うこと\n";
    exit 1;
}
print "check-host-keys: ok ($file)\n";
PERL
