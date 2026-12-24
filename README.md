# term_ayet_hadis

Terminal her açıldığında rastgele bir âyet meali ve bir hadis basan C programı.

## Kaynaklar
- **Âyet:** Elmalılı Hamdi Yazır meali, Tanzil.net (`tr.yazir`), 6236 âyet.
- **Hadis:** HadeethEnc.com (Türkçe), yalnızca sahih/hasen dereceli olanlar.
  Her hadisle birlikte râvi (metnin başında), kaynak kitap (Buhârî, Müslim,
  Muttefekun aleyh…) ve sıhhat derecesi basılır.

Âyet ile hadis birbirinden bağımsız ve rastgele (`getrandom`) seçilir.
Çalışırken internet gerekmez.

## Kullanım
    ./build.sh                  # derle
    ./ayet_hadis                # âyet + hadis
    ./ayet_hadis -a / -H        # yalnızca âyet / yalnızca hadis
    perl tools/veri_indir.pl    # verileri yeniden indir (data/)

`NO_COLOR` ayarlıysa renk kullanılmaz. `AYET_HADIS_DATA` ile veri dizini değiştirilebilir.

## Terminal açılışı
`~/.bashrc` sonunda şu blok var: (bunun ekli olmasi gerekiyor)

    if [[ $- == *i* ]] && [[ -x "$HOME/Documents/term_ayet_hadis/ayet_hadis" ]]; then
        "$HOME/Documents/term_ayet_hadis/ayet_hadis"
    fi
