## Muson ve Akım

### İlk devreni kur

1. İki demir külçesini çapraz koyarak makas yap. Bakır külçesini seçip **E** ile sol eline geçir. Sağ eline makası al. Gökyüzüne bakıp sağ tuşu basılı tut. Her 0,85 saniyede bir bakır tel kesersin. Bakır cevheri de kullanılabilir.
2. Ortaya bir tel, dört kenarına birer yün koy. Renkleri karıştırabilirsin. Dört kablo alırsın.
3. Dönen bir mile aynı eksende jeneratör bobini bağla. Kabloyu eline alıp önce bobine, sonra şaltere sağ tıkla. Şalterden lambaya ikinci bir kablo çek. Şalteri boş elle aç. Lamba yerine TNT bağlarsan akım geldiğinde fitil yanar.
4. Depolama için bobin ile şalter arasına pil ekle. Her bağlantıyı akış yönünde sırayla çek. Bir kablo en fazla 24 blok uzanır. Her çıkış ve giriş tek hat kabul eder. İngiliz anahtarıyla kaynak cihaza sağ tıklayarak kabloyu geri alırsın.
5. Kablonun suya değen kısmını kurut. Kısa devre geçince bağlantı yeniden çalışır. Pilin üzerindeki çubuklar şarjını gösterir. Yerleştirilmiş pillerdeki enerji dünyayla kaydedilir. Pili kırarsan şarjı kaybolur.

![Çalışan devrede motor, bobin, Nano Elmas pil, şalter ve lamba](docs/screenshots/current.png)

### Çalışma masası

Her hücre soldan sağa okunur. Çizgi boş yuvayı gösterir. Tarif.exe içinden de tariflere bakabilirsin.

| Ürün | Üst sıra | Orta sıra | Alt sıra |
| --- | --- | --- | --- |
| Bobin | Tel · Tel · Tel | Demir · Mil · Demir | Tel · Tel · Tel |
| Şalter | – · Çubuk · – | Demir · Tel · Demir | – · Taş · – |
| Lamba | Cam · Cam · Cam | Cam · Tel · Cam | – · Demir · – |
| Çinko pil | – · Tel · – | Bakır · Çinko cevheri · Bakır | – · Demir · – |
| Nano Elmas tüplü pil | Cam · Tel · Cam | Çinko cevheri · Elmas blok · Çinko cevheri | Cam · Titanyum · Cam |
| Poyraz fanı | – · Demir · – | Demir · Mil · Demir | – · Dişli · – |

Demir, bakır ve titanyum için külçe kullan. Çinko damarları 4–23 arasındaki yüksekliklerde bulunur. Bir elmas blok için dokuz işlenmiş elmas gerekir. Bloku tekrar dokuz elmasa ayırabilirsin. Dolu çinko pil tek lambayı 15 saniye, Nano Elmas pil 15 dakika besler. Kapalı şalter enerji harcamaz.

### Poyraz ve atölye

- Fanı X eksenindeki mile bağla. Dönüş işareti hava yönünü belirler. İleri yönde altı blok boyunca eşyaları taşır. Hava suyun içinden geçerse renkli yün beyazlaşır, çakıl çakmak taşına dönüşür. Lavın içinden geçen hava fırın tariflerini uygular. İşlenecek yığını akımda en az 0,36 saniye tut.
- Mikserin dikey dişlisi, beyaz demir huni ve kayış bağlantısı yenilendi. Kayışın üstüne takılan huni, yanındaki kazan veya sandığa hizalanır. İngiliz anahtarıyla akışı tersine çevir.
- Kare kazana su, boya ve yün ver. Mikser çalışınca çıkış hunisi boyanmış yünü aktarır. Huniye bir eşya veya on tür seçebileceğin filtre listesi takabilirsin. Liste için ortadaki yünü sekiz çubukla çevrele.

### Keşif ve kontroller

- **Ctrl + sağ tık** ile uygun bir yapı bloğunu veya boş sandığı iki elle kaldır. Yerleştirmek için tekrar sağ tıkla. Dolu sandıklar, makineler ve yanan bloklar yerinde kalır.
- **E** iki eldeki yığınları değiştirir. Kılıcı seçtiğinde karakter havaya atıp yakalar. Kılıç kombosunda önceki isabetten 0,30–0,64 saniye sonra gelen isabet %22 ek hasar verir.
- **!build home1** yakınında kuru, yeterince düz ve önceki yapılarınla çakışmayan bir yere simetrik ev kurar. Kapı koordinatlarını sohbette gösterir. Komut malzeme tüketmez.
- Petrol yer altında cepler oluşturur ve deniz tabanında bulunur. Özellikle kumluk arazide nadir yüzey fışkırmaları görülür. Boş kovayla kaynaktan alıp kuru bir yere dök. Yayılan petrolü tekrar kovaya alamazsın.
- Yağmur ormanında kapok ağaçları, koyu çimen, eğrelti otları ve tukanlar, resiflerde mercanlar ve vatozlar var. **!rain 1**, **!rain 2** ve **!rain 3** hafif yağmur, orta yağmur ve sağanağı dener. **!rain 0** yağışı keser. **!rain auto** biyomun doğal yağışına döner.
- Zombiler ve vampirler gündüz yanarak ölür. Canlılar kaydedilir. Şelale serpintisi yoğunlaştırıldı.

### Kayıtlarını koru

Yeni sürümü ayrı bir klasöre çıkar. Önceki world.dat ve inventory.dat dosyalarını birlikte yedekle. Vadi için valley.dat ile valley-items.dat dosyalarını kullan. Dünya üretimi değiştiğinden eski kayıtlardaki doğal bitki ve maden dağılımı değişebilir. Yeni kayıt biçimini eski sürümde açma.
