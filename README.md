# TerraCore

## Muson ve Akım

[Windows paketini indir](https://github.com/anomalydevv/TerraCore/releases/latest/download/TerraCore-Windows.zip) ve arşivi çıkar. Oyunu **run.bat**, üretim rehberini **Tarif.exe** ile aç.

[Devre kurulumu, yeni tarifler ve kontroller](SURUM.md) · [Mimari kılavuzu](MIMARI.md) · [Mikser ve kazan](MIKSER.md)

![Bobinden pilsiz veya pilli aydınlatmaya](docs/screenshots/current.png)

| `!build home1` | Yağmur ormanı |
| --- | --- |
| ![Ahşap ev ve sundurması](docs/screenshots/home1.png) | ![Kapok ağaçları arasında sağanak](docs/screenshots/muson.png) |

## Oyun içi görüntüler

| Vadi | Şelale |
| --- | --- |
| ![Çam ormanı ile kumluk alan arasındaki nehir](docs/screenshots/valley.png) | ![Kayalıkların üzerinden dökülen şelale](docs/screenshots/waterfall.png) |
| **Atölye** | **Mekanik testere** |
| ![Atölyedeki sandık ve taşıma bandı](docs/screenshots/workshop.png) | ![Mil bağlantılı mekanik testere ve dikey bıçak](docs/screenshots/sawmill.png) |

## Windows sürümü

GitHub Releases bölümünden TerraCore-Windows.zip dosyasını indir, tamamını çıkar ve run.bat ile aç. Tek başına TerraCore.exe kullanıyorsan aynı sürümün assets klasörü yanında olmalı.

## GitHub güncellemesi

Git, GitHub CLI, Python 3.10+, CMake, Ninja ve C derleyicisi gerekir. Oyunu kapat. İlk kullanımda GitHub CLI hesabını gh auth login ile bağla. GitHub-Guncelle.bat dosyası oyunu derler, testleri çalıştırır ve anomalydevv/TerraCore deposunun main dalını günceller. EXE ve oynanabilir ZIP dosyasını sürüm notlarıyla yayımlar. İlk sürümden sonra isteğe bağlı açıklama için SURUM.md dosyasını güncelle. Otomatik notlar değişen dosya gruplarını da listeler. Yerel paket denemesi için GitHub-Guncelle.bat --kontrol kullanılabilir. Kayıtlar ve yerel Git geçmişi gönderilmez. Uzaktaki dal başka bir yerde değişirse işlem durur.

Gece zombi ve vampirler yaratıcı modda da görünür. Bu modda saldırmazlar. Hayatta kalma modunda dövüşmek için açık arazide !mode 0 ve !gece komutlarını kullan.

## Vadi ve otomatik ağaç çiftliği

**Dünya seçimi** — Mevcut dünya için `run.bat`, yeni vadi için `run-valley.bat` kullan. Önce açık oyunu kapat. Vadi, `valley.dat` ve `valley-items.dat` dosyalarını kullanır. İlk açılışta arazi tohumu 63'tür. İlk baktığın yönde yaklaşık 37 blok ileri ve 37 blok sağda şelale bulunur. Önceki dünyalarda arazi sürümü korunur. `!regen` etkin dünyayı değiştirir. Vadi'ye geçmek için gerekmez.

**Fidan** — Çamı kökünden keserek fidan alabilirsin. Elde üretimde üst sıraya iki çam yaprağı, sol alta bir çubuk koy. Çim veya toprağa dik ve üstünde dokuz blok boşluk bırak. Yakında durduğunda yaklaşık 45 saniyede büyür. Kökün üstünde durursan sen çekilene kadar bekler.

**Mekanik testere** — Çalışma masasının üst sırasına üç demir levha, orta sıraya küçük dişli, mil ve küçük dişli, alt sıraya üç tahta koy. Yaratıcı menüde **Teknoloji → Üretim** ve **Doğa → Bitkiler** bölümlerini kullan. Hızlı deneme için Enter ile `!give testere 1` ve `!give fidan 4` yaz.

1. İleri bakarken testereyi yere yerleştir. Dişler fidana baksın. Anahtarla sağ tıklayarak ters yön, üstten kesim ve ilk yön arasında geçiş yap.
2. Yan girişine dönen bir mil bağla. Bıçağın önündeki kareye fidan dik. Mil hızı dakikada 16 devirse olgun ağacın kesimi dört saniye sürer. Kesim sonrası testere aynı yere otomatik fidan diker. Yapılardaki kütükler korunur.
3. Bıçağın karşı tarafına, testereyle aynı yükseklikte bir kayış veya sandığa bağlı huni yerleştir. Tek sıra dizilimi **sandık → huni → testere → fidan** şeklindedir. Çıkış yoksa ürünler testerenin üstüne düşer. Dolu sandığa sığmayanları yerde bekletme.
4. Yukarı bakan bıçak için yere dik bakarak yerleştir. Kütük veya taşla sağ tıkla ya da malzemeyi üstüne bırak. Bir kütük beş tahta, bir taş bir kesme taş verir. Dönüş yönü çıkış tarafını belirler. Dönen bıçak oyuncuya ve canlılara zarar verir.

**Bitkiler ve zemin** — Kaktüsü kuma ya da kaktüsün üstüne, yosunu su kaynağında tabana ya da bir yosunun üstüne yerleştir. Aynı bitkinin parçaları birleşir. Ortasını kırınca desteksiz uçları düşer. Kum ve çakıl alttaki desteği kaybedince düşer, su içinde yavaşlar.

**Testler** — `ctest --test-dir build/game --output-on-failure` arazi, kayıt, üretim ve hasat testlerini de çalıştırır. Görüntüler `build` klasöründe. Model kaynağı `assets/forge/Foundry.blend`, ses üretimi `tools/footsteps.py` dosyasındadır. Bıçak yönü ve mil aktarımı için [Create mekanik testere belgesi](https://github.com/Creators-of-Create/Create/wiki/Mechanical-Saw) referans alındı. Otomatik yeniden dikim ve tarifler TerraCore'e özgüdür.

## Kıyı, atölye ve gece

**Üretim** — Hayatta kalma modunda Tab ile çantanı aç. Masadan uzaktayken dört yuvanın her birine bir tahta koyup çalışma masasını üret. Masayı yere yerleştir. Dört blok içinde Tab ile veya masaya boş elle sağ tıklayarak 3 × 3 üretimi aç. Dokuz demir ya da dokuz titanyum külçesi bir blok verir. Bloğu tek başına üretime koyarsan dokuz külçeyi geri alırsın. Yaratıcı menüde ikisi de **Bloklar → Metal** altında.

**Yapı tezgâhı** — Çalışma masasında üst sıranın iki köşesine birer demir külçesi, tam ortaya bir çalışma masası koy. Üzerinde testere, çekiç ve çiviler bulunan tezgâhı sağ tıkla aç.

**Yumurtalar** — Yaratıcı modda Tab → Moblar (7) sekmesini aç. Zombi, vampir, inek, domuz, koyun veya tavşan yumurtasını seçip üzerinde iki blok boşluk olan kuru zemine sağ tıkla. Aynı anda yumurtayla 16 düşman ve 16 hayvan çağırabilirsin. Bu canlılar uzaklaşınca kaybolabilir. Zombi ve vampirler, yumurtadan çıkanlar dahil, gündüz alev alıp can kaybeder. Canlılar ve doğma süreleri dünyayla kaydedilir. Yaratıcı modda seni hedef almazlar. Hayatta kalma modunda seni görürlerse yaklaşırlar. Görüşü kaybettiklerinde iki saniyeye kadar son gördükleri yere yönelirler.

**Zaman ve TNT** — Tam gün ve gece döngüsü 9 dakika sürer. TNT yakındaki oyuncuyu ve serbest eşyaları savurur. Mesafe arttıkça kamera daha az sarsılır. Taş ve metal, toprağa göre patlamaya daha dayanıklıdır.

**Depot** — Tab → Teknoloji → Taşıma bölümünde bulunur. Üretmek için üst sıraya üç demir külçesi, ortaya bir tahta ve alt sıraya üç tahta koy. Elde eşya varken masaya sağ tıklayıp bırak, boş elle sağ tıklayıp al. Pres elindeyken masanın üst yüzüne sağ tıkla. Oyun bir blok boşluk bırakır. Presi motor veya mille çalıştırarak bakır ve demir külçelerini levhaya çevirebilirsin.

**Bant bağlantıları** — Depot’u bandın çıkışına aynı yükseklikte koy. Masa doluyken sıradaki eşya bantta bekler. Sandığa aktarmak için huniyle bandın üstüne sağ tıkla. Huninin hemen arkasına, huniyle aynı yükseklikte bir sandık koy. Sandık önceden yerleştirilmişse huni bağlantıyı kendisi bulur.

**Gece dövüşü** — Enter ile sohbeti aç. Hayatta kalmak için `!mode 0`, geceyi denemek için `!gece`, gündüze dönmek için `!gunduz` yaz. Gece açık arazide en fazla bir zombi ve bir vampir yaklaşır. Kılıçla sol tıkla, birer saniye içinde üç kez isabet ettir. Üçüncü vuruş düşmanı geri iter. Yüzünü düşmana dönüp sağ tuşu basılı tutarsan daha az hasar alırsın. Sarı saldırı göstergesi dolmadan hemen önce savunmaya geçersen ilk 0,2 saniyede darbeyi savuşturup düşmanı sersemletebilirsin.

**Balık ve ateş** — Balığa vur, düşen çiğ balığı al ve yakıtlı fırında pişir. Pişmiş balığı seçip sağ tıkla. Tokluk 38 puan artar. Tokluk en az %96 iken yanmıyorsan ve yeni hasar almadıysan saniyede 1,4 can puanı yenilersin. Lavda hareket yavaşlar. Çıktıktan sonra yanma 2,65 saniyeye kadar sürer. Suya girerek hemen sönebilirsin.

## Yaratıcı menü ve motor

Sohbete `!mode 1` yazıp Tab ile kataloğu aç. Kategoriyi piksel simgesiyle veya 1–6 tuşlarıyla seç. Tekerlek ve sağ/sol oklar sayfa değiştirir. Sol tık bir eşya, sağ tık tam yığın alır. Eşyayı soldaki çantaya veya hızlı erişim yuvasına bırak.

**Teknoloji → Üretim** altında yaratıcı motor, mekanik ısıtıcı, buhar kazanı ve buhar motoru bulunur. Yaratıcı motora boş elle veya motor elindeyken sağ tıkla. Kadranın altındaki sürgü 0–512 RPM (dakikadaki devir sayısı) aralığında çalışır. Ok tuşlarıyla birer, Shift ile on altışar değiştir. Home durdurur, End tam hıza çıkarır. Değişiklik anında uygulanır. Tab, Esc, Enter veya sağ tık paneli kapatır. Mil elindeyse sağ tık mile bağlantı yapar. Yan yana motor koymak için Shift ile sağ tıkla.

## Mekanik ısıtıcı

Isıtıcıyı kazanın hemen altına yerleştir ve yan girişine yatay bir mil bağla. Mil iki yönde de çalışır. Devir arttıkça bakır plaka kızarır. Mil durunca ısı üretimi kesilir.

- Her ısıtıcı 32 devir/dakikada tam güce ulaşır. Tam güçte tek bir ısıtıcı, 20 °C’deki dolu bir kazan bloğunu yaklaşık 25 saniyede kaynatır.
- Daha geniş bir kazanın altına ısıtıcıları yan yana diz. Her plakanın üstü kazana değmeli ve mili dönmeli. Kazana baktığında çalışan ısıtıcı sayısını görürsün.
- Her ek tam güçlü plaka, buhar çıkışının üst sınırını ilk plakanın gücünün %15’i kadar artırır. Toplam artış %45 ile sınırlıdır. Sonraki plakalar suyun daha çabuk kaynamasını sağlar.
- 3 × 3 × 2 boyutunda dolu bir kazanı ısıtmak için altına dokuz ısıtıcı yerleştir. Üç sırayı aynı yönde hizala ve uçlarına birbirine geçen üç küçük dişli tak. Birini döndürmen yeterli. Tam güçte soğuk su bir dakikadan biraz uzun sürede kaynar.

## Buhar gücü

1. Kazanı mekanik ısıtıcı, meşale, alev, sıcak fırın veya lav üzerine yerleştir. Doğrudan altındaki hücre ısı verir. Çakmakla yakılan alev için ateşin bulunduğu boşluğu bırak. Meşale yavaş, lav hızlı ısıtır.
2. Her kazan parçası 1.000 L su alır. Altı yüzünden birbirine değen parçalar tek hazne olur. Çapraz komşular ve cam tanklar ayrı kalır. Dolu su kovasıyla sağ tıkla veya pompa ve boru kullan. Boş kova, en az 1.000 L varken su alır.
3. Buhar motorunun tabanını kazanın üstüne ya da yanına koy. Motor iki blok yüksekliğindedir. Üst parçanın yatay mil yönünü yerleştirme önizlemesinde kontrol et. Mil ya da dişliyi üst parçaya bağla.
4. Buhar işaretli bakır kazana bak. Su miktarı, sıcaklık ve basınç ekranın altında görünür. 100 °C’de su kaynar. Isı arttıkça ve hazne doldukça üretim artar. Birden çok çıkış buharı paylaşır. Su azalınca güç düşer. Mil durursa bağlı makinelerin yükünü kontrol et.
5. **Çıkışsız kazan 5 barda uyarır, 8 barda patlar.** Isıyı kesmek veya motor takmak basıncı düşürür. Patlama birleşik kazanı parçalar ve yakındaki oyuncuya hayatta kalma modunda hasar verir. Çevredeki sandıklar korunur. Bu değerler oyunun denge ayarlarıdır.

Çalışma masasında tarifleri yukarıdan aşağıya diz. Nokta boş yuvayı gösterir.

| Eşya | Üst sıra | Orta sıra | Alt sıra |
|---|---|---|---|
| Mekanik ısıtıcı | 3 bakır levha | Taş, mil, taş | 3 taş |
| Buhar kazanı | 3 bakır levha | Demir levha · Demir levha | 3 bakır levha |
| Buhar motoru | · Mil · | Demir levha, dişli, demir levha | Bakır levha, boru, bakır levha |

## Görüntü ve testler

Mağara sisi, aydınlatılan yüzeylerde yerel olarak azalır. Meşalenin duvar ve zemin modeli, pirinç bilezikli ahşap sap ve hareketli alev kullanır. Kalabalık ateşlerde uzak alevlerin örnek sayısı ve parçacıkları azalır.

`ctest --test-dir build/game --output-on-failure` ile çalıştırılan `steam` testi motoru, mil hızını, su bağlantılarını, ısıyı, patlama ve kayıtları denetler. `relay_smoke` oyun içi görüntüleri `build` dizinine yazar. 64 alev için tek başına çizim süresini ölçmek üzere PowerShell'de `$env:RELAY_FIRE_BENCH='1'` ayarından sonra `.\TerraCore.exe --test` çalıştır. Normal testlere dönmek için `Remove-Item Env:RELAY_FIRE_BENCH` kullan.


## Hedef paneli, lav ve yaratıcı katalog

- Dört blok mesafedeki hedefin adı ve 3B simgesi ekranın üstünde görünür.
- Tab ile yaratıcı kataloğu aç. Bloklar, Ekipman, Teknoloji, Doğa ve Diğer sekmelerinde alt türleri seç. Sayfa değiştirmek için fare tekerleğini veya okları kullan.
- Hayatta kalma modunda boş kovayla lav kaynağına sağ tıkla. Dolu kovayla bir yüzeye sağ tıklayarak lavı dök. Akıntıdan kova doldurulmaz.
- Lav aşağı akar ve zeminde sınırlı mesafeye yayılır. Kaynağı alınca çekilir. Suyla temas eden lav taşlaşır, buhar ve kıvılcım çıkarır.
- Mağarada sis gün ışığına ve tavan örtüsüne göre koyulaşır. Yeraltını görmek için sohbete `!cave` yaz.

## Build Crafter

Üretim alanında üst sıranın iki ucuna birer demir külçesi, orta sıranın ortasına bir çalışma masası koy. Build Crafter'ı yere yerleştir ve sağ tıkla. Çantadaki malzemeyi sol tıkla alıp makine yuvasına sağ tıklayarak tek parça koyabilirsin. Sol tıkla bütün yığını aktarabilirsin.

- **Taş** ile 10 farklı sütun, kesme taş, taş merdiven, korkuluk, kaide ve rozetli taş yapabilirsin.
- **Tahta** ile direk, çit, masa, sandalye, kitaplık, kasa, merdiven, kepenk, bank ve saksı yapabilirsin.
- Modele tıklayınca bir malzeme harcanır ve ürün çantana eklenir. Çantada yer yoksa malzeme korunur. Tab ile çıkınca kalan malzeme çantana döner. Yapı parçaları tek blokluk dekorlardır.

## Çevre ve hareket

Kum tepelerindeki kaktüsler kuma yerleştirilebilir. Derin mağaralarda ışık saçan lav gölcüklerine basmak hayatta kalma modunda hasar verir. Lav yüzeyi hareketlidir ve lav bulunduğu yerde kalır. Yakında uçan ateş böceklerinin kanatlarını görebilirsin. Üçüncü şahısta karakterin gövdesi virajlara, ayak altındaki boşluklara ve yere inişe tepki verir. Durduğunda yakındaki ışık kaynaklarına bakar.


## Mağaralar ve taşıma

- Oyun ekranında **G** ile seçili yuvadan bir eşya, **Ctrl + G** ile yığının tamamını baktığın yöne at. Eşya sınırı dolduğunda yığın sende kalır.
- Hareketli kayışa çıkarsan milin dönüş yönünde taşınırsın. Duran kayışta eşyalar bekler. Uçta huni varsa sandığa aktarılır, boş çıkışta ileri fırlar.
- Sohbete `!cave` yaz. Hayatta kalmada yüklü bölgedeki aydınlık bir mağaranın koordinatlarını gösterir. Yaratıcı modda (`!mode 1`) seni o mağaraya götürür.
- Dikiti, kalsiti ve ateş böceği kolonisini zemine, sarkıtı tavana koy. Ateş böceklerinin ışığı koloninin çevresine yayılır.
- Altın en fazla Y=13, titanyum Y=9, elmas Y=6 seviyesinde oluşur. Y=0 katmanında değerli cevher yoktur.
- Güncel dünya kayıtlarında doğal yer altı arazisi aynı tohumdan yeni kurallarla hesaplanır. Kaydedilmiş blok düzenlemeleri sonradan uygulanır. `!regen` dünyayı sıfırlar, güncelleme için gerekmez.

Oyun ve kayıtlar aynı klasördedir. `run.bat --version` sürümü oyun penceresi açmadan gösterir. Windows'ta ikinci açılış, çalışan pencereyi öne getirir. Alt+Tab ile başka pencereye geçtiğinizde oyun ve ses durur. Testler ses aygıtını açmaz.

Bu klasördeki `run.bat` doğrudan yanındaki `TerraCore.exe` dosyasını açar. Kayıtları başka bir klasörden almak istersen önce oyunu kapat ve elindeki kayıtları yedekle. `world.dat` ile `inventory.dat` dosyalarını birlikte taşı.

## Taşıma hattı

[Demir huni, yön değiştirme, filtre listesi ve yün boyama kılavuzu](MIKSER.md)

1. Yosunu sığ sularda topla ve yakıtla fırında kurut. Yaprak için çam ağacından **Pine leaves** topla.
2. Aynı yükseklikte iki paralel yatay mil yerleştir. Millerin merkezleri arasında en fazla 16 blok olsun. Araları boş kalsın.
3. **Mechanical belt** elindeyken iki mile sırayla sağ tıkla. İlk mile tekrar tıklamak seçimi iptal eder. Bir mile motor veya el krankı bağla. Dönüş yönünü değiştirince taşıma yönü de değişir.
4. Kayışın çıkış ucundan iki blok ileriye sandık koy. **Demir huni** ile sandığın kayışa bakan yan yüzüne sağ tıkla. Huni uç mil ile sandığın arasındaki boşluğa oturur.
5. Örneğin tuğla tutarken kayışa sağ tıkla. Boş elle sağ tıklayarak eşyayı geri alabilirsin. Sandığın 30 yuvası dolarsa eşya çıkışta bekler. Sandığı kırmadan önce içini boşalt.
6. **Wrench** ile kayışa sağ tıklamak kayışı söker. Borunun hedeflediğin yüzüne sağ tıklamak çıkışı açar veya kapatır. Pompaya sağ tıklamak akış yönünü tersine çevirir. Oklar çıkışı gösterir. Tankları üst üste koyduğunda alt tank önce dolar.

### Tarifler

| Ürün | Üst sıra | Orta sıra | Alt sıra |
|---|---|---|---|
| Anahtar | Demir, boş, demir | Boş, demir, boş | Boş, çubuk, boş |
| Kayış | 3 kuru yosun | 3 çam yaprağı | Boş |
| Demir huni | Demir, boş, demir | 3 demir | Boş, demir, boş |
| Filtre listesi | 3 çubuk | Çubuk, yün, çubuk | 3 çubuk |
| Sandık | 3 tahta | Tahta, boş, tahta | 3 tahta |
| 4 tuğla | 2 taş | 2 taş | Boş |
| Kapı | 2 tahta | 2 tahta | 2 tahta |

Demir için külçe kullan. Kapıyı yerleştirirken iki blok yüksekliğinde boşluk bırak. Kapının iki yarısına da sağ tıklayabilirsin.

Modeller için `assets/forge/Foundry.blend` ve `tools/foundry.py`, tuğla ve tahta renkleri ile normal haritaları için `tools/masonry.py` kullanılır.

Yaratıcı modda eldeki yığını silmek için sağdaki katalogda herhangi bir eşyaya tıklayın.

Oyunu `TerraCore.exe` veya `run.bat` ile açın. Çalıştırılabilir dosyayı, `assets/Avatar.glb` ve `assets/shaders/` ile aynı klasör düzeninde tutun. Oyun için Blender gerekmez.

| Tuş | İşlev |
| --- | --- |
| W, A, S, D | Kameraya göre hareket |
| Fare | Bakış, dış kamerada karakterin çevresinde dönme |
| V | Birinci şahıs ve dış kamera arasında geçiş |
| Fare tekerleği | Dış kamerayı yaklaştırma ve uzaklaştırma |
| Shift | Koşma |
| Tab | Çanta, ekipman, üretim ve yaratıcı modda eşya kataloğu |
| Çift Space | Yaratıcı modda uçuşu aç veya kapat |
| 1–7 | Hızlı erişim yuvasını seç |
| Sol tuşu basılı tut | Blok kır |
| Sağ tık | Yerleştir veya etkileşime gir |
| Esc | Çıkış |

Tam dayanıklılık 6 saniyelik koşuya yeter. Gösterge boşalınca tekrar koşabilmek için en az %25 dolması gerekir.

## Oyun modları ve yüzme

Enter ile sohbeti aç, komutu yaz ve Enter ile gönder.

- `!mode 0` hayatta kalma moduna geçirir ve uçuşu kapatır. Yeni dünyalarda varsayılan mod budur.
- `!mode 1` yaratıcı modu açar. Çantan, zırhın ve boş yuvaların korunur. Tab menüsünde **Yaratıcı** sekmesinden sol tıkla bir eşya, sağ tıkla tam yığın al. Çantadaki veya hızlı erişim çubuğundaki bir yuvaya sol tıkla yerleştir. **Eldekini sil** imleçteki yığını siler.
- Yaratıcı modda blokları tek sol tıkla kırabilirsin. Eşya düşmez, yerleştirirken bloklar tükenmez, can ve açlık azalmaz. Dolu fırını kırdığında içindeki eşyalar çantaya döner. Yer yoksa önce fırını boşalt.
- Uçuşu açıp kapatmak için Space tuşuna art arda iki kez bas. Uçarken Space ile yüksel, Ctrl ile alçal, Shift ile hızlan. Mod ve yaratıcı uçuş durumun dünya ile kaydedilir.
- Suda hareket ederken Shift tuşunu basılı tutarsan karakter yüzüstü serbest stile geçer. Yüzeyde kalmak için Space, dalmak için Ctrl kullan. V ile dış kameradan izleyebilirsin.

## Mil, dişli ve su gücü

Tab ile 3×3 üretim alanını aç. Her malzemeyi ayrı bir kareye koy. Demir külçesini demir cevherini fırında eriterek elde edebilirsin.

| Parça | Tarif | Tezgâh |
| --- | --- | --- |
| Mil (Shaft) | Aynı sütunda alt alta 2 demir külçesi | Gerekmez |
| Küçük dişli (Cogwheel) | 1 mil ve 1 tahta, herhangi iki karede | Gerekmez |
| Büyük dişli (Large cogwheel) | 1 mil ve 2 tahta, herhangi üç karede | Gerekmez |
| El krankı (Hand crank) | Bir sırada 3 tahta, ortadaki tahtanın hemen altında 1 mil | Gerekmez |
| Küçük su çarkı (Water wheel) | Ortada 1 mil, çevresindeki 8 karede tahta | Gerekir |
| Büyük su çarkı (Large water wheel) | Ortada 1 küçük su çarkı, çevresindeki 8 karede tahta | Gerekir |

Mil, bakış yönünün en güçlü eksenini izler. Yukarı veya aşağı bakınca dikey (Y), yana bakınca yatay (X ya da Z) yerleşir. Önizleme yeşilse sağ tıklayarak yerleştir. Kırmızıysa çevrede boşluk bırak veya ekseni değiştir. Büyük su çarkının döneceği düzlemde 3×3 alan bırak.

Dişli tutarken bağlı dişlinin kenarına nişan al. Kılavuz iki küçük dişliyi bitişik, küçük ve büyük dişliyi çapraz, iki büyük dişliyi iki kare arayla hizalar. Merkeze nişan alarak mil boyunca devam edebilirsin. Yan yana dişliler zıt yönde döner. Büyük dişli küçük dişliyi iki kat hızla çevirir.

Krankı milin ucuna tak. Boş elle kranka bakıp sağ tuşu basılı tut. Dönerken açlık saniyede fazladan 0,1 yüzde puan azalır. Bir parçaya boş elle baktığında dönüş hızını (RPM) ve bağlı parçaların yükünü / kapasiteyi (SU) görürsün. Yük kapasiteyi aşarsa veya güç kaynakları birbirine ters düşerse sistem durur. Fazla yükü ya da uyumsuz bağlantıyı çıkarınca tekrar çalışır.

| Kaynak | Devir/dakika | Kapasite |
| --- | --- | --- |
| El krankı | 16 | 128 SU |
| Küçük su çarkı | 8 | 256 SU |
| Büyük su çarkı | 4 | 512 SU |

Mil devir başına 1 SU, küçük dişli 2 SU, büyük dişli 4 SU yük oluşturur. Su çarkını yatay bir mile bağla. Suyu merkezden küçük çark için bir, büyük çark için iki kare yana ve birkaç kare yukarıya dök. Akıntı kanatların bir yanından aşağı inmeli. Durgun su güç vermez. Karşı tarafa akan su dönüşü tersine çevirir.

Hızlı deneme için sohbette `!give shaft 8`, `!give cogwheel 4`, `!give large_cogwheel`, `!give hand_crank`, `!give water_wheel`, `!give large_water_wheel` ve `!give water_bucket` komutlarını kullanabilirsin.

## Ortam sesleri ve performans

Açık arazide rüzgâr, kuşlar ve gece sesleri duyulur. Örtülü alana girince dış ortam sesleri kısılır. Adımlar, blok hareketleri, eşya toplama ve hayvan sesleri dinleyiciye göre yönlenir. Duvarlar sesi zayıflatır ve yüksek frekansları süzer. Geniş kayalık odalar belirgin, açık alanlar hafif yankı verir. Dar ve dolu alanlarda yankı kesilir. Su altında sesler boğuklaşır.

Varsayılan kare hızı hedefi 120 FPS. Kenar yumuşatma varsayılan olarak kapalı. Daha yüksek görüntü kalitesi için PowerShell'de `$env:RELAY_MSAA='4'` ayarıyla oyunu açabilirsin. F3 anlık ve ortalama FPS'yi gösterir.

## Sohbet ve eşya komutları

F3 ile FPS, kare süresi ve blok cinsinden dünya koordinatlarını açıp kapatabilirsin. Suda hareket etmediğinde yavaşça batarsın. WASD ile yüz, Space ile yüksel, Ctrl ile dal ve Shift ile hızlan. `!fly on` uçuşu açar. Aynı tuşlarla uçabilir, tuşları bırakarak havada durabilirsin. `!fly off` yerçekimini geri getirir.

Enter ile yerel sohbeti aç. Mesajı veya komutu Enter ile gönder, Esc ile iptal et. Boş satırda yukarı ok son mesajı getirir. `!give` yazınca eşya listesi açılır. Yukarı ve aşağı oklarla seçim yapıp Tab ile tamamla. Adet yazmazsan bir tane alırsın. Yeterli yer yoksa komut envanteri değiştirmez.

- `!regen` yeni bir tohumla dünya oluşturur ve seni başlangıç noktasına taşır. Envanterin ve zırhın kalır. Yapılar, fırınlar ve içindekiler eski dünyada kalır. Her yenileme önceki dünyanın kaydını `world.previous.dat` dosyasına yazar. Yalnızca son yedek tutulur.
- `!clear` envanteri, hızlı erişim çubuğunu, kuşanılan zırhı, eldeki eşyayı ve üretim ızgarasını temizler. Dünyayı ve fırınları değiştirmez.
- `!give sand 32`, `!give gravel 16` ve `!give snow 8` ile kum, çakıl ve kar al.
- `!give tnt 12` ile 12 TNT al.
- `!give flint 1` ile bir çakmak taşı al.
- `!give lighter` veya `!give çakmak` ile çakmak al.
- `!give stone 64` ile 64 taş al.

## Çakmak ve ateş

Doğal taş kırdığında normal taşın yanında %20 olasılıkla çakmak taşı (Flint) düşer. Tab ile üretim alanını aç. Bir çakmak taşı ve bir normal taşı aynı satırda yan yana yerleştir. Sıraları fark etmez. Bir çakmak (Lighter) elde edersin. Tezgâh gerekmez.

Çakmakla sağ tıkladığın zemin, duvar veya tavan yüzeyi tutuşur. Aynı düzlemde yan yana duran alevler birleşir. Ateş 1,35 saniye sonra aynı düzlemdeki bitişik odun, tahta, çam yaprağı ve yün yüzeylerine sıçrar. Yayılma ilk noktadan iki blokla sınırlıdır. Yanan bloklar tüketilmez. Alevin tutunduğu blok kaldırılırsa, yanan yüzey kapanırsa veya yüzeye su gelirse ateş söner.

TNT'yi sağ tıkla yerleştir. Çakmağı seçip TNT'ye sağ tıkla. Üç saniye sonra patlama zeminde çukur açar, yakındaki oyuncuya hasar verir ve yakındaki TNT'lerin fitilini ateşler. Sohbet ve envanter açıkken süre işlemeye devam eder. Çakmakla üstü boş başka bir bloğu yakarsan alev altı saniye sonra söner. Alevler ve geri sayım oyun kapanınca kaydedilmez.

## Su ve kova

Yeni dünyalarda okyanuslar, adalar, geniş kıtalar, kumlu ve çakıllı kıyılar, çöller, çayırlar, ormanlar ve karlı dağlar oluşur. Eski kayıtlar kendi arazi düzenini korur. Yeni üretime geçmek için `!regen` kullan. Bir kova üretmek için üretim alanında üst sıranın sağ ve sol köşelerine ve ikinci sıranın ortasına birer demir külçesi koy. Ayrıca sohbetten `!give bucket 1` veya `!give water_bucket 1` kullanabilirsin.

Boş kovayla kaynak suya sağ tıkla. Dolu kovayla bir yüzeye sağ tıklayınca suyu o yüzeyin önüne dökersin. Su önce aşağı iner, yere ulaşınca yanlara doğru yayılır. Akıntıdan kova doldurulamaz. Kaynağı kaldırırsan beslediği akıntı çekilir. Suya girince hareket yavaşlar. Yükselmek için boşluk tuşunu basılı tut.

Su kaynakları dünya kaydında saklanır. Akıntılar bölge yüklenince mevcut bloklara göre tekrar oluşur.

## Meşale ve kayıt

Kömür cevherini kırınca kömür düşer. Üretim alanında bir kömürün hemen altına bir çubuk koyarak dört meşale yapabilirsin. Tezgâh gerekmez. Meşaleyi seçtiğinde çevren aydınlanır. Kalıcı ışık için sağ tıkla yerleştir.

Oyun her beş saniyede bir ve normal çıkışta kayıt alır. `world.dat` dünya tohumunu, bölgeyi, blok değişikliklerini, fırınları, günün saatini, konumu ve bakış yönünü saklar. `inventory.dat` taşınan eşyaları saklar. Yedek alırken oyun kapalıyken iki dosyayı birlikte kopyala. Yerdeki eşyalar ve hayvanların konumları kaydedilmez.

## Karakteri başka bir projede kullanma

`assets/Avatar.glb` bağımsız bir glTF 2.0 dosyasıdır. Yaklaşık 1,18 metre boyundaki beyaz, yüzsüz modelin tek malzemesi, 15 kemikli iskeleti ve dört animasyonu bu dosyadadır. Dış doku gerekmez. Ölçek metredir. Modelin ayakları yer düzlemindedir. Blender'da ön yön −Y, GLB'de +Z eksenidir.

| Klip | 30 kare/sn hızda süre | Kullanım |
| --- | --- | --- |
| Idle | 96 kare | Bekleme ve nefes |
| Walk | 16 kare | İki adımda 0,88 m yürüyüş |
| Run | 12 kare | İki adımda 1,80 m koşu |
| Reach | 32 kare | Birinci şahıs için kol pozu ve salınım |

Hareket klipleri yerinde oynar. Dünya konumunu oyun günceller. Birinci şahısta aynı iskelet kullanılır. Oyun başı gizler, kol pozunu bakışa uyarlar ve bacakları hareket yönüne çevirir.

## Düzenleme

`assets/Avatar.blend` Blender 4.3.2 ile oluşturuldu. Zaman çizelgesinde varsayılan olarak Idle oynar. Diğer klipleri Dope Sheet içindeki Action Editor'dan seçebilirsiniz. İskeleti görmek için 3B görünümde Show Overlays düğmesini açın. Oyuna yeniden aktarırken klip ve kemik adlarını koruyun. Baş ve gövde ayrı ağlar olmalı.

Kaydettiğiniz Blender düzenlemelerini oyuna aktarmak için proje kökünde şu komutu çalıştırın. Komut yalnızca GLB dosyasını yeniler.

```powershell
$blender = ".\build\blender-4.3.2-windows-x64\blender.exe"
& $blender -b assets/Avatar.blend --python-exit-code 1 -P tools/avatar/export.py
```

Modeli koddan sıfırdan üretmek için aşağıdaki komutu kullanın. Bu işlem hem `.blend` hem de `.glb` dosyalarının üzerine yazar. Elle yaptığınız düzenlemeleri önce ayrı bir kopyada saklayın.

```powershell
& $blender -b --factory-startup --python-exit-code 1 -P tools/character.py
```

## Derleme ve doğrulama

CMake 3.20+, Git, Ninja ve C11 uyumlu bir derleyici gerekir. İlk yapılandırma raylib 5.5 kaynaklarını indirir. Yerel kopya için ilk komuta `"-DFETCHCONTENT_SOURCE_DIR_RAYLIB=$((Resolve-Path build/raylib).Path)"` ekleyebilirsiniz.

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/game
ctest --test-dir build/game --output-on-failure
& $blender -b assets/Avatar.blend --python-exit-code 1 -P tests/avatar.py
```

Varsayılan derlemede testler açıktır. Yalnızca motoru derlemek için yapılandırmadan sonra `cmake --build build/game --target relay_engine` çalıştırın. Testleri ve `--test` desteğini dağıtım sürümünden çıkarmak için yapılandırmada `-DBUILD_TESTING=OFF` kullanın.

- `engine_animation` yalnızca motoru kullanır. Pencere açmadan iki kemikli bir örnekle poz dönüşümünü, döngüleri ve animasyon harmanlamayı sınar.
- `movement` 30, 60 ve 120 Hz'de hareketi ve dayanıklılığı, ayrıca kamera sınırlarını ve geri adımları denetler.
- `relay_smoke`, `TerraCore.exe --test` komutunu çalıştırır. Gizli bir OpenGL 3.3 penceresinde oyun içi kareleri denetleyip `build/` altına kaydeder.
- `machines` dişli oranlarını, yük sınırını, su akışını, kayıtları ve hayvan davranışlarını denetler.
- `acoustics` küçük odada, açık havada, su altında ve geniş mağarada ses yayılımını denetler.
- Windows'ta `$env:RELAY_BENCH='1'` ayarıyla `.\TerraCore.exe --test` çalıştırıldığında sabit tohumla 180 karelik uçuş ölçümü yapılır. Süreler ekran kartının kareyi bitirmesini de kapsar. Normal testlere dönmek için `Remove-Item Env:RELAY_BENCH` kullan.
- `tests/avatar.py` Blender içinde kemik ağırlıklarını, zemin temasını ve döngülerin birleştiği pozları doğrular.

## Mimari

[Modüller, oyun döngüsü, kare kazan örneği ve testler](MIMARI.md)

`relay_engine` ile `relay_game` ayrı statik kütüphanelerdir. Oyun motora bağlanır. Motorun derlenmesi için yalnızca raylib gerekir. `TerraCore` uygulaması iki kütüphaneyi birleştirir.

| Klasör | Sorumluluk |
| --- | --- |
| `app/` | Başlangıç, pencere ayarları, komut satırı ve kapanış |
| `engine/include/engine/` | Motorun dışarı açtığı C arayüzleri |
| `engine/src/runtime.c` | Pencere ömrü, kare süresi, güncelleme ve çizim döngüsü |
| `engine/src/animation.c` | İskelet doğrulama, klip örnekleme, poz harmanlama ve kemik matrisleri |
| `engine/src/skinned_model.c` | İskeletli model, klip ve gölgelendirici kaynaklarını yükleme, çizme ve serbest bırakma |
| `game/include/relay/` | Uygulamanın kullandığı `RelayCreate`, `RelayPlay` ve `RelayDestroy` işlevleri |
| `game/src/game.c` | Oyun durumunu oluşturma, simülasyon ve çizim sırası |
| `game/src/input/` | Tuş ve fare girdilerini oyun komutlarına dönüştürme |
| `game/src/player/` | Hareket, dayanıklılık ve adım zamanlaması |
| `game/src/camera/` | Birinci şahıs ve dış kamera davranışları |
| `game/src/avatar/` | Karakterin kemik ve klip adları, poz seçimi, birinci şahısta başı gizleme |
| `game/src/world/` ve `game/src/render/` | Arazi, su, ışık ve gökyüzü |
| `game/src/workshop/` | Makineler, sıvı tesisatı, taşıma ve üretim |
| `game/src/interaction/`, `game/src/inventory/` ve `game/src/ui/` | Etkileşim, eşya kuralları ve ekranlar |
| `game/src/ecology/`, `game/src/audio/` ve `game/src/persistence/` | Canlılar, sesler ve kayıt işlemleri |
| `assets/` ve `tools/avatar/` | Model, gölgelendiriciler ve Blender üretim araçları |
| `tests/` | Motor, oyun ve Blender testleri |

Yeni bir karakter, hareket ya da kamera kuralını ilgili `game/src/` modülünde tanımlayın. Birden fazla oyunda kullanılabilecek iskelet ve çizim işlemlerini `engine/` içinde tutun. Yeni kaynak dosyalarını ait oldukları kütüphanenin `CMakeLists.txt` dosyasına ekleyin.

## Atölye ve su tesisatı

Yaratıcı modda `!mode 1` yazıp Tab ile kataloğu açın. Motoru yerleştirin ve boş elle sağ tıklayarak kadrandan 0–512 RPM arasında hız seçin. Motor bağlı sistemdeki yük sınırını kaldırır. Aynı hatta farklı hızlarda iki motor bağlarsanız sistem durur.

Presi sağlam bir zeminin iki blok yukarısına, arada bir blok boşluk kalacak şekilde kurun. Yandaki kare mil girişine yatay bir mil ve güç kaynağı bağlayın. El krankı, motor veya su çarkı kullanabilirsiniz. Bakır ya da demir külçesiyle prese veya altındaki zemine sağ tıklayın. Pres aynı alanda duran uygun eşyaları da algılar. Mil döndüğü sürece pres boşken de her turda bir kez inip kalkar. Mil durunca piston olduğu yerde kalır. Piston en alt noktaya ulaştığında uygun bir külçe varsa darbe sesi duyulur ve külçe aynı metalden bir levhaya dönüşür. Boş elle prese sağ tıklayarak ya da levhaya yaklaşarak ürünü alın. Yerdeki eşyaları oyundan çıkmadan önce toplayın.

Fırında kum eriterek cam elde edebilirsiniz.

| Tezgâhta üretim | Üst sıra | Orta sıra | Alt sıra |
| --- | --- | --- | --- |
| Pres | Demir külçesi, küçük dişli, demir külçesi | Ortada mil | 3 demir külçesi |
| 4 bakır boru | 3 bakır levha | Boş | 3 bakır levha |
| Pompa | Ortada küçük dişli | Boru, demir levha, boru | Ortada mil |
| Tank | 3 bakır levha | İki uçta cam | 3 bakır levha |

Su pompasının kare milini dişliye bağlayın. Damla işareti pompa gövdesini gösterir. **Mavi girişte** ok pompaya, **turuncu çıkışta** boruya bakar. Kaynak suyu bir boruyla girişe, çıkışı başka bir boruyla tanka veya kazana bağlayın. Bağlantı ağızları boruların konumuna göre yer değiştirir. Anahtarla (Wrench) pompaya sağ tıklayarak akışı tersine çevirebilirsiniz.

Mil döndükçe iç çark döner. Su taşınırken kanatlar parlak turkuaz görünür. Pompaya baktığınızda yönleri ve saniyede taşınan litreyi görürsünüz. Kaynak bloğu eksilmez. Debi, RPM başına saniyede 4 litredir. Denemek için sohbette `!give pompa` veya `!give rotary_pump` yazın.

Aynı yükseklikte kenarları bitişik tanklar en fazla 3×3 alanda birleşir. Her tank 1.000 litre ekler. Boş veya dolu kovayla sağ tıklayarak 1.000 litre aktarabilirsiniz. Tankı kırmadan önce içini boşaltın.

Blok dokularını yeniden üretmek için NumPy ve Pillow kurulu bir Python ortamında `python tools/atlas.py` çalıştırın. Oyun açıldığında cevher kabartmaları ve tortul malzemeler atlasın ayrılmış bölümlerine hesaplanır.

## Yerel çalışma klasörü

Güncel kaynaklar, çalıştırılabilir dosya ve aktif kayıtlar bu dosyanın bulunduğu klasörde. Git geçmişine `git log --oneline`, son kaydedilen sürümden sonraki değişikliklere `git status` ile bakabilirsiniz. Hazır derlemeyi `cmake --build build/game` ile güncelleyin. Oyun içi test görüntüleri `build/steam-engine.png`, `build/pump.png` ve `build/pump-reversed.png` dosyalarına yazılır.

## Blender modelleri

Mekanik ısıtıcı, buhar motoru, kazan, meşale, mil, el krankı, pres, motor, dişliler, su çarkları, pompa, boru, levha ve tank modelleri `assets/forge/Foundry.blend` dosyasında. Doku atlası için Pillow ile `python tools/enamel.py`, ardından `blender -b --factory-startup -P tools/foundry.py` çalıştırın. İkinci komut Blender dosyasını ve FDR2 model verisini yeniden oluşturur. Elle yaptığınız model değişikliklerini önce ayrı bir dosyaya kaydedin.


Zombi ve vampirin Blender kaynağı `assets/gear/Nightwatch.blend` dosyasında. Modelleri `tools/nightwatch.py` üretir. Adım sesleri için `tools/footsteps.py` kullanılır.

## Görüntü ve oynanış testleri

Proje klasöründe `ctest --test-dir build/game --output-on-failure` testleri çalıştırır. `workshop_gallery` yan yana dizilmiş yapı parçalarını gündüz ve meşale ışığında `build/materials-day.png` ve `build/materials-night.png` dosyalarına kaydeder. `survival` aynı yükseklikteki dört çatının altında gökyüzü aydınlığını karşılaştırır.

Kıyı ölçümü için PowerShell'de aşağıdaki komutları kullan. 0 suyu, 1 araziyi, 2 tam sahneyi ölçer. Her bölümde 12 ısınma karesinden sonra 72 kare ölçülür. Testler ayrı bir dünya kullanır.

```powershell
$env:RELAY_SHORE = '1'
$env:RELAY_FULLHD = '1'
try { .\TerraCore.exe --test }
finally { Remove-Item Env:RELAY_SHORE, Env:RELAY_FULLHD }
```
