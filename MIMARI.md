# TerraCore mimari kılavuzu

Oyunu açmak için proje kökündeki **TerraCore.exe** dosyasını çalıştır. Model ve sesler için yanındaki `assets/` klasörünü koru. Kodda bir özellik arıyorsan aşağıdaki tablodan başla. Örnek olarak [mikser ve kazan kurulumunu](MIKSER.md) adım adım izleyebilirsin.

## Oyun nasıl çalışıyor?

1. [app/main.c](app/main.c) komut satırı seçeneklerini okur, pencereyi açar ve oyunu başlatır.
2. [game/src/game.c](game/src/game.c) içindeki `RelayCreate` kayıtlı dünyayı yükler veya arazi üretir. Çizim ve ses kaynaklarını hazırlar.
3. `RelayPlay`, [motorun döngüsüne](engine/src/runtime.c) güncelleme ve çizim işlevlerini verir. Normal oynanışta `RelayStep` çevreyi, oyuncuyu, canlıları, etkileşimleri ve makineleri günceller. `dt` son kareden bu yana geçen saniyedir.
4. `RelayDraw` kamerayı ve ışığı ayarlar, dünyayı ve makineleri çizer, ardından ekran arayüzünü gösterir. Makine hızını ve sıvı miktarını güncelleme aşamasında değiştir. Çizim aynı durumu farklı kameralarla gösterebilmeli.
5. `SaveSession` kalıcı oturumlarda yaklaşık beş saniyede bir ve çıkışta kaydı günceller. `RelayDestroy` kaynakları serbest bırakır.

**Katmanlar** — `app` uygulamayı başlatır. `relay_game` oyun kurallarını içerir ve `relay_engine` üzerinden pencere, iskelet animasyonu ve model hizmetlerini kullanır. Motor oyun kurallarına bağlı değildir. Dışarıdan kullanılan işlevler [game.h](game/include/relay/game.h) içinde, ortak oyun durumu [game_state.h](game/src/game_state.h) içindedir.

## Hangi dosyayı değiştirmeliyim?

Aşağıdaki yollar `game/src/` altında başlar.

| İhtiyaç | Konum | Görev |
|---|---|---|
| Blok ve arazi | `world/` | `blocks.c` blok tanımları, `voxel.c` arazi ve hücreler, `stream.c` hareketle yüklenen bölgeler, `water.c` sıvı akışı |
| Dünya görüntüsü | `render/` | Arazi çizimi, aydınlatma, ufuk |
| Tuşlar ve hareket | `input/`, `player/` | Girdiyi komuta çevirme, hareket ve dayanıklılık |
| Kamera ve karakter | `camera/`, `avatar/` | Görüş, poz ve karakter çizimi |
| Dünyayla etkileşim | `interaction/` | Blok seçimi, kırma, yerleştirme ve ateş |
| Eşyalar | `inventory/` | `items.c` yığınlar ve yere düşenler, `craft.c` tarifler, `handcraft.c` eşya geometrisi |
| Makineler | `workshop/` | Güç, üretim, taşıma ve makine modelleri |
| Canlılar ve ses | `ecology/`, `audio/` | Canlılar, balıklar, gece davranışları ve ortam sesleri |
| Ekranlar | `ui/` | Envanter ekranı, depolama, motor ayarları, sohbet ve göstergeler |
| Kayıt | `persistence/` | `session.c` dünya biçimi, `save.c` geçici dosya üzerinden güvenli yazma |
| Dış kaynak | `third_party/` | Blok tanımlarını okumada kullanılan jsmn ayrıştırıcısı |

`Terrain` dünyadaki blokları ve değişiklikleri, `Landscape` çizim kaynaklarını tutar. `Machines` yerleştirilen makineleri hızlı aramak için bir dizin oluşturur. Dünya değiştiğinde dizin yeniden kurulabilir. Kareler arasında bir makineye işaretçi saklamak yerine konumuyla tekrar `MachineAt` çağır.

## Atölye kodu

Diğer modüller [machines.h](game/src/workshop/machines.h) üzerinden makinelere ulaşır. [machine_internal.h](game/src/workshop/machine_internal.h) yalnızca atölye içindeki ortak yardımcılar içindir.

| Dosya | Sorumluluk |
|---|---|
| `machines.c` | Yerleşim, konum dizini, güç aktarımı, mikser ve güncelleme sırası |
| `plumbing.c` | Pompalar, borular, tanklar ve kazanla kova alışverişi |
| `press.c` | Presin çalışma alanı, vuruşu ve ürünü |
| `conveyors.c` | Bantlar, sandıklar ve eşya hareketi |
| `funnel.c` | Huni yönü, eşya seçimi, kazan girdileri ve boyanmış yün çıkışı |
| `forestry.c` | Ağaç büyümesi, testere ve ürün aktarımı |
| `steam.c` | Buhar sistemi ve ısı ilişkisi |
| `machine_parts.h`, `machine_models.c` | Model parçalarının sırası, yüklenmesi ve serbest bırakılması |
| `machine_draw.c` | Dünyadaki makine, yerleşim önizlemesi ve eşya çizimi |

### Örnek — kare karıştırma kazanı

1. `interaction/mining.c` sağ tıklamayı işler. `BasinBucket` kazanın durumunu değiştirir. 0 boş, 1 su, 2 lav anlamına gelir. Buhar kazanının kod adı `BOILER`, karıştırma kazanınınki `BASIN`.
2. `StepMachines` mikserin iki hücre altında kazan ve arada boşluk arar. Güç geldiğinde çırpıcı iner. Yeterince alçaldığında kazanın girdap açısı değişir.
3. `machine_draw.c` gövdeyi ve kare sıvı yüzeyini sabit çizer. Yalnızca `BasinSwirl` döner. Böylece köşeler duvarların dışına çıkmaz.
4. Modelin kaynağı [tools/foundry.py](tools/foundry.py) dosyasıdır. Blender'da ayrı bir işlemde üret. Betik açık sahneyi sıfırlar. Proje kökünde, Blender komutu erişilebilirken `blender -b --factory-startup --python-exit-code 1 -P tools/foundry.py` çalıştırılır. Çıktılar `assets/forge/Foundry.blend` ve oyunun okuduğu `foundry.bin` dosyalarıdır.
5. Parça eklerken üretim sırasını, `machine_parts.h` sırasını, `machine_models.c` ad listesini ve `world/voxel.h` içindeki model dizisinin boyutunu birlikte güncelle. Oyun ile model paketini birlikte dağıt.

### Filtre ve canlı kayıtları

- `Stack.allow` filtre kartının on eşya kimliğini tutar. `StoreStack` yalnız aynı kimliğe ve aynı listeye sahip yığınları birleştirir. Kartı başka bir yuvaya taşırken tüm yapıyı kopyala.
- `Change.state` hunide 0 giriş, 1 çıkıştır. İlk depo yuvası filtreyi taşır. Kazanda ilk üç yuva boya, yün ve sonuç için ayrılır. Kaynak ancak hedef eşyayı kabul ettiğinde azalır.
- `persistence/session.c` eski sandık kayıtlarını ve yeni filtreli kayıtları ayırt eder. `ui/storage.c` önceki iki çanta biçimini okuyabilir. Yeni çanta biçimi sürüm 3'tür.
- `persistence/population.c` düşmanların, hayvanların ve balıkların durumunu saklar. Kayıt tümüyle doğrulandıktan sonra canlılar geri yüklenir. `LoadLife` modelleri hazırlarken kayıtlı canlıların üstüne yeni sürü oluşturmaz.
- `tests/logistics.c` filtreyi, kayış aktarımını, dolu sandığı ve kayıt dönüşünü denetler. `tests/survival.c` gündüz hasarını sınar. Görsel denemeler `build/mixer.png`, `build/filtered-intake.png`, `build/filter-list.png`, `build/sunburn.png` ve `build/waterfall.png` dosyalarına yazılır.

## Yeni özellik ekleme ve doğrulama

- En yakın modülde bir C dosyası aç. Dosya içindeki yardımcıları `static` tut. Başka dosyaların kullandığı işlevleri ilgili başlık dosyasında bildir.
- Yeni `.c` yolunu [game/CMakeLists.txt](game/CMakeLists.txt) içine ekle. Başlıkları `#include "workshop/machines.h"` örneğindeki gibi `game/src` kökünden belirt.
- Kayıt alanı değişiyorsa eski dünyaların nasıl okunacağını da tanımla. Bellek adreslerini ve çizim kaynaklarını kaydetme. Kayıt testinde dosyayı ayrı bir deneme yoluna yazıp tekrar yükle.
- Davranış testi için `tests/machines.c`, taşıma için `tests/logistics.c`, görüntü ve tam oyun akışı için `tests/smoke.c` örneklerini izle.

### Windows üzerinde derleme

Proje kökünde C derleyicisi, CMake, Ninja ve Git gerekir. İlk kurulum raylib 5.5 kaynaklarını indirir. Açık oyun çalıştırılabilir dosyayı kilitliyorsa derlemeden önce kapat.

```powershell
cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/game --target all catalog_export
ctest --test-dir build/game --output-on-failure
```

Yalnızca atölye ve ilgili oyun sahnesi için `ctest --test-dir build/game -R '^(machines|logistics|steam|relay_smoke)$' --output-on-failure` kullan. `relay_smoke` iki kare yüzeyin dört köşesini ve girdap hareketini denetler. Görüntüyü `build/mixer.png` dosyasında incele.

**Oyun açılmazsa** önce çalışma klasörünü ve `assets/forge/foundry.bin` dosyasının uygulama ile aynı sürümden geldiğini kontrol et. **Kayıt okunamazsa** orijinal dosyayı sakla. `world.dat` ve `valley.dat` ayrı dünyalardır.

## Muson ve Akım modülleri

| Sistem | Giriş noktası | Sorumluluk |
| --- | --- | --- |
| Dünya üretimi | [voxel.c](game/src/world/voxel.c) | Aynı tohum ve mutlak koordinatlarla kapok, çinko, petrol ve resif üretir. Oyuncu değişikliklerini en son uygular. |
| Atmosfer | [weather.c](game/src/world/weather.c) | Yakın çevrenin çatı ve habitat verilerini aralıklarla yeniler. Yağış şiddetini yumuşatarak değiştirir. Tukan ve vatozlar çevre animasyonlarıdır. Kalıcı sürüye eklenmezler. |
| Sıvı | [water.c](game/src/world/water.c) | OilBucket önce envanterin sığmasını denetler. Weather içindeki OilFlow, dökülen petrolü her 0,28 saniyede en fazla 12 hücre değiştirerek yayar. |
| Ev | [home.c](game/src/world/home.c) | Site 13 × 13 tabanı kontrol eder. Piece simetri için yatay uzaklığın mutlak değerini kullanır. EditBlock değişiklikleri kaydeder, FlushEdits çizimi toplu yeniler. |
| Elektrik | [electric.c](game/src/workshop/electric.c) | StepCircuit önce bobinleri, sonra pilleri, ardından şalterleri çözer. Çizim ve su denetimi aynı kablo eğrisini kullanır. Fan mil devrini okur. |
| El etkileşimleri | [mining.c](game/src/interaction/mining.c) | Taşıma, kesme ve kablo seçimi normal yerleştirmeden önce değerlendirilir. Envanter ve eller [storage.c](game/src/ui/storage.c) içinde saklanır. |
| Görünürlük | [landscape.c](game/src/render/landscape.c) | GroupFaces yüzleri altı yöne ayırır. Eğik yapraklar ayrı tutulur. Gölgeler tüm modeli kullanır. Görüş yönüne göre arka yüz grupları elenir. |

### Kayıt biçimi ve sınırlar

Dünya düzenlemelerindeki kablo uçları mutlak koordinatla saklanır. CIRCUITS bayrağı olmayan eski kayıtlarda 241–243 üst kapı parçasına dönüştürülür. Yönü artık alt parça belirler. Pilin state değeri kalan lamba saniyesidir. Şarj kayda girer, anlık akım ve kısa devre yüklemeden sonra yeniden hesaplanır. Cep biçimi 4, sürüm 1–3 kayıtlarını da kabul eder. Blok numaraları bir bayttır. Yeni kimlik eklemeden önce eşya ve yön tablolarını birlikte incele. Tüm değerler kullanımda.

### Tekrar deneme

```powershell
cmake --build build/game --target all catalog_export
ctest --test-dir build/game -R "tempest|muson_gallery" --output-on-failure
& ./tools/Build-Tarif.ps1
```

İlk test devre, kısa devre, şarj, TNT, fan, yağış, ev ve kayıt dönüşünü sınar. İkinci test el kontrollerini çalıştırır ve build klasörüne home1.png, current.png ve muson.png yazar. Görüntü yükünü karşılaştırmak için RELAY_BENCH değerini 1 yaparak TerraCore.exe --test çalıştır. Aynı denemeyi RELAY_FULL_FACES değişkeni tanımlıyken tekrarlamak tam yüz çizimini kullanır. İki ayar da test süreciyle sınırlıdır.

[Blender üreticisi](tools/foundry.py) model parçalarını [makine parça tablosuyla](game/src/workshop/machine_parts.h) aynı sırada dışa aktarır. Yağmur ve makas sesleri [storm.py](tools/storm.py) ile tekrar üretilebilir. Poyraz fanı için [Create geliştiricilerinin fan açıklamasından](https://github.com/Creators-of-Create/Create/wiki/Encased-Fan/7338ef451350d1f70ed89b7713a641f81160c7fa) yararlanıldı. Kod ve model TerraCore için üretildi.
