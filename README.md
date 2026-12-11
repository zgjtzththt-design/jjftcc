# Realistic Sun & Atmosphere (GTA SA Mobile - AML)

ملفات مود شمس واقعية متكاملة لمحمل المودات **AML (Android Mod Loader)** لـ **GTA San Andreas Android** (يدعم `armeabi-v7a` و `arm64-v8a` عبر البحث الديناميكي عن الرموز داخل `libGTASA.so` بدون الاعتماد على عناوين ثابتة قابلة للكراش).

## هيكل الملفات
- `jni/Android.mk` — ملف بناء المكتبة المشتركة `libRealisticSun.so` مع تحسينات الأداء (`-O3 -ffast-math`).
- `jni/Application.mk` — إعدادات المعماريات (`armeabi-v7a arm64-v8a`) و `c++_static`.
- `jni/mod/` — ترويسات AML (`amlmod.h`, `iaml.h`, `logger.h`, `config.h`).
- `jni/GTASATypes.h` — تعريفات RenderWare و محرك GTA SA المتوافقة مع 32-bit و 64-bit.
- `jni/SunConfig.h` — تحميل والتحقق من حدود الإعدادات من `RealisticSun.ini`.
- `jni/RealisticSun.h` / `jni/RealisticSun.cpp` — محرك رسم الشمس الواقعية (هالة الغلاف الجوي، أشعة Godrays محسوبة مسبقاً، توهج عدسة أنامورفيك، عدسات متعددة الطبقات، وتدرج ألوان الساعة الذهبية).
- `jni/main.cpp` — نقطة دخول AML والربط مع دوال `CCoronas::DoSunAndMoon` و `CCoronas::RenderSunReflection` و `CTimeCycle::Update`.
- `RealisticSun.ini` — ملف الإعدادات القابل للتعديل.

## طريقة البناء (Android NDK)
1. تأكد من تثبيت **Android NDK** وإضافة `ndk-build` إلى المسار `PATH`.
2. من المجلد الرئيسي للمشروع نفّذ:
   ```bash
   ndk-build NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=jni/Android.mk NDK_APPLICATION_MK=jni/Application.mk
   ```
3. ستجد الملفات الناتجة داخل:
   - `libs/armeabi-v7a/libRealisticSun.so`
   - `libs/arm64-v8a/libRealisticSun.so`

## التركيب داخل اللعبة
1. انسخ ملف `libRealisticSun.so` المناسب لمعمارية جهازك إلى:
   `/Android/data/com.rockstargames.gtasa/mods/`
2. انسخ ملف `RealisticSun.ini` إلى:
   `/Android/data/com.rockstargames.gtasa/configs/RealisticSun.ini`
