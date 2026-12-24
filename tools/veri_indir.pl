#!/usr/bin/env perl
# Veri indirme betigi (yalnizca bir kez calistirilir).
#
#  - Ayetler : Tanzil.net, Elmalili Hamdi Yazir meali (tr.yazir)
#  - Hadisler: HadeethEnc.com API, Turkce; yalnizca Sahih / Hasen dereceliler
#
# Cikti (UTF-8, satir basina bir kayit, alanlar TAB ile ayrilir,
# metin icindeki satir sonlari "\n" olarak kacislanir):
#   data/ayetler.tsv : sure_no  ayet_no  meal
#   data/hadisler.tsv: id  hadis  kaynak  derece
#
# Kullanim: perl tools/veri_indir.pl [proje_dizini]

use strict;
use warnings;
use JSON::PP;
use File::Basename qw(dirname);
use Cwd qw(abs_path);

my $root = $ARGV[0] // dirname(dirname(abs_path($0)));
my $data = "$root/data";
mkdir $data unless -d $data;

my $json = JSON::PP->new->utf8;

sub fetch {
    my ($url) = @_;
    for my $try (1 .. 5) {
        my $out = qx(curl -sS --fail --max-time 30 "$url");
        return $out if $? == 0 && length $out;
        warn "  tekrar deneniyor ($try): $url\n";
        sleep 2 * $try;
    }
    die "indirilemedi: $url\n";
}

sub clean {
    my ($s) = @_;
    $s //= '';
    $s =~ s/\x{200c}//g;          # zero-width non-joiner
    $s =~ s/\r\n?/\n/g;
    $s =~ s/\t/ /g;
    $s =~ s/^\s+|\s+$//g;
    $s =~ s/\n+/\\n/g;
    return $s;
}

# ---------------- Ayetler ----------------
print "Elmalili meali indiriliyor (tanzil.net)...\n";
my $txt = fetch("https://tanzil.net/trans/?transID=tr.yazir&type=txt-2");
utf8::decode($txt);
open my $af, '>:utf8', "$data/ayetler.tsv.tmp" or die $!;
my $na = 0;
for my $line (split /\n/, $txt) {
    next unless $line =~ /^(\d+)\|(\d+)\|(.*)$/;
    print $af join("\t", $1, $2, clean($3)), "\n";
    $na++;
}
close $af;
die "beklenmeyen ayet sayisi: $na\n" unless $na == 6236;
rename "$data/ayetler.tsv.tmp", "$data/ayetler.tsv" or die $!;
print "  $na ayet yazildi.\n";

# ---------------- Hadisler ----------------
my $api = "https://hadeethenc.com/api/v1";
print "HadeethEnc kategorileri aliniyor...\n";
my $roots = $json->decode(fetch("$api/categories/roots/?language=tr"));

my %ids;
for my $cat (@$roots) {
    my $page = 1;
    while (1) {
        my $r = $json->decode(fetch(
            "$api/hadeeths/list/?language=tr&category_id=$cat->{id}&page=$page&per_page=100"));
        $ids{$_->{id}} = 1 for @{ $r->{data} };
        last if $page >= $r->{meta}{last_page};
        $page++;
    }
}
my @ids = sort { $a <=> $b } keys %ids;
printf "  %d farkli hadis bulundu, ayrintilar indiriliyor...\n", scalar @ids;

open my $hf, '>:utf8', "$data/hadisler.tsv.tmp" or die $!;
my ($nh, $skip, $i) = (0, 0, 0);
my %grades;
for my $id (@ids) {
    $i++;
    my $h = eval { $json->decode(fetch("$api/hadeeths/one/?language=tr&id=$id")) };
    if (!$h || !$h->{hadeeth}) { $skip++; next; }
    my $grade = clean($h->{grade});
    $grades{$grade}++;
    # Yalnizca sahih ve hasen (li-zatihi / li-gayrihi dahil) hadisler
    if ($grade !~ /sah[iı]h|hasen/i) { $skip++; next; }
    print $hf join("\t", $id, clean($h->{hadeeth}), clean($h->{attribution}), $grade), "\n";
    $nh++;
    print "  $i/", scalar @ids, "\n" if $i % 100 == 0;
    select(undef, undef, undef, 0.15);   # sunucuya nazik davran
}
close $hf;
rename "$data/hadisler.tsv.tmp", "$data/hadisler.tsv" or die $!;
print "  $nh hadis yazildi, $skip atlandi.\n";
print "  Derece dagilimi:\n";
binmode STDOUT, ':utf8';
printf "    %-40s %d\n", $_, $grades{$_} for sort { $grades{$b} <=> $grades{$a} } keys %grades;
print "Tamam.\n";
