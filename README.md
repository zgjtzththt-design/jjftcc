# GTA 6 Realistic Police System (GTA SA Mobile - AML)

مود نظام شرطة مستوحى من **GTA 6** لمحمل المودات **AML (Android Mod Loader)** لـ **GTA San Andreas Android**، يدعم معماريتي `armeabi-v7a` و `arm64-v8a` عبر البحث الديناميكي عن رموز `libGTASA.so`.

## المميزات الأساسية
1. **نظام الشهود وتأخير البلاغ (Witness & 911 Dispatch)**:
   - عند ارتكاب جريمة بسيطة دون وجود شرطة مباشرة، يبدأ عداد إبلاغ 911 (`4.2 ثانية` افتراضياً).
   - إذا هربت من محيط الجريمة (`42 متر`) قبل انتهاء البلاغ، يتم إلغاء المطاردة تلقائياً!
   - الجرائم الخطيرة ضد الشرطة أو الانفجارات تفعّل البلاغ فوراً.
2. **نظام البحث والاختفاء (Active Pursuit vs Searching)**:
   - أثناء وجود رؤية مباشرة للشرطة: حالة `POLICE: VISUAL CONTACT` مع نبض أضواء الدورية الأحمر والأزرق أعلى الشاشة.
   - عند كسر خط الرؤية: يتحول إلى وضع `SEARCHING - EVADE` مع شريط تقدم يعتمد على عدد النجوم وحالة الطقس (المطر والضباب يسهّلان الهروب).
3. **تصعيد تكتيكي ذكي (Tactical Escalation)**:
   - ضبط أعداد أفراد الشرطة، سيارات الدورية، ونسبة إغلاق الطرق والحواجز (`Roadblocks`) بشكل متدرج وواقعي من النجمة 1 إلى 6.

## هيكل الملفات
- `jni/Android.mk` و `jni/Application.mk`
- `jni/mod/` (`amlmod.h`, `iaml.h`, `logger.h`, `config.h`)
- `jni/GTASATypes.h`
- `jni/PoliceConfig.h`
- `jni/GTA6Police.h` و `jni/GTA6Police.cpp`
- `jni/main.cpp`
- `GTA6Police.ini`
- `.github/workflows/build.yml`

## البناء والتركيب
- يتم البناء تلقائياً عبر **GitHub Actions**، أو محلياً بالأمر:
  ```bash
  ndk-build NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=jni/Android.mk NDK_APPLICATION_MK=jni/Application.mk
  ```
- انسخ `libGTA6Police.so` إلى: `/Android/data/com.rockstargames.gtasa/mods/`
- انسخ `GTA6Police.ini` إلى: `/Android/data/com.rockstargames.gtasa/configs/GTA6Police.ini`
