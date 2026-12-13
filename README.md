# GTA 6 Focus (Slow-Motion) — GTA SA Android (AML)

مود محاكاة ميزة **التركيز (Focus - إبطاء الزمن)** من GTA 6 للعبة **GTA San Andreas Android** عبر محمل المودات **AML (Android Mod Loader)**.

## طريقة التحكم والمزايا
- **زر رفع الصوت (`AKEYCODE_VOLUME_UP` = 24)**: تفعيل وضع التركيز وإبطاء الزمن (`CTimer::ms_fTimeScale = 0.35f`) إذا توفرت طاقة، مع فلتر بنفسجي خفيف على الشاشة.
- **زر خفض الصوت (`AKEYCODE_VOLUME_DOWN` = 25)**: إلغاء التركيز فوراً في نفس اللحظة وإعادة السرعة (`1.0f`) وإزالة الفلتر البنفسجي.
- **حجب شريط الصوت**: يتم اعتراض وحجب الحدثين عبر `Java_com_nvidia_devtech_NvEventQueueActivity_keyEvent` لإخفاء شريط صوت النظام أثناء اللعب.
- **شريط الطاقة (10 ثوانٍ)**: حد أقصى `10` ثوانٍ للاستخدام الفعلي بالوقت الحقيقي، ويعاد شحنه تلقائياً عند الإيقاف.

## البناء عبر Android NDK أو GitHub Actions
```bash
ndk-build NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=jni/Android.mk NDK_APPLICATION_MK=jni/Application.mk
```
بعد البناء انسخ `libGTA6Focus.so` إلى `/Android/data/com.rockstargames.gtasa/mods/` و `GTA6Focus.ini` إلى `/Android/data/com.rockstargames.gtasa/configs/`.
