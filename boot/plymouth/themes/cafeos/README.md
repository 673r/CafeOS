# CafeOS Plymouth Theme

Bu dizinde Plymouth boot splash için gerekli görsel dosyalar bulunmalıdır:

## Gerekli Dosyalar

1. **logo.png** (400x400px önerilir)
   - CafeOS ana logosu
   - PNG formatında, şeffaf arka plan
   - Açılış sırasında ekranın ortasında görünecek

2. **progress_box.png** (400x20px önerilir)
   - İlerleme çubuğu arka planı
   - Açık gri veya beyaz çerçeve

3. **progress_bar.png** (400x16px önerilir)
   - İlerleme çubuğu dolgu görseli
   - Mavi veya yeşil renk önerilir

## Logo Oluşturma

Basit bir CafeOS logosu oluşturmak için ImageMagick kullanabilirsiniz:

```bash
# Basit metin tabanlı logo
convert -size 400x400 xc:transparent \
    -font Liberation-Sans-Bold -pointsize 72 \
    -fill white -stroke black -strokewidth 2 \
    -gravity center -annotate +0+0 "CafeOS" \
    logo.png

# İlerleme çubuğu kutusu
convert -size 400x20 xc:transparent \
    -fill none -stroke white -strokewidth 2 \
    -draw "roundrectangle 0,0 399,19 5,5" \
    progress_box.png

# İlerleme çubuğu
convert -size 400x16 xc:transparent \
    -fill "#0099ff" -stroke none \
    -draw "roundrectangle 2,2 398,14 3,3" \
    progress_bar.png
```

## Kurulum

Bu tema Buildroot derleme sürecinde otomatik olarak `/usr/share/plymouth/themes/cafeos/` dizinine kopyalanacaktır.
