// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include "ported.h"
#include "launcher_math.h"
#include "gnu23.h"
#include <math.h>
#include <string.h>

struct control_options control_options(float d, int screen_width) {
    return (struct control_options){
        .plain = {ga_dp(16,d), ga_dp(12,d), ga_dp(42,d), 0},
        .icon = {ga_dp(64,d), ga_dp(16,d), ga_dp(40,d), ga_dp(18,d)},
        .start = ga_dp(16,d), .symbol = ga_dp(30,d), .vertical = ga_dp(5,d),
        .gap = ga_dp(6,d), .next = ga_dp(25,d), .track_w = ga_dp(60,d),
        .track_h = ga_dp(26,d), .line = gnu_max(1, ga_dp(1,d)),
        .check = screen_width * 4 / 100
    };
}

int control_setup(int event, bool enable, bool enabled, bool wanted, bool granted) {
    int flags = enable || enabled ? SETUP_ENABLED : 0;
    switch (event) {
    case SETUP_OPEN:
        // A stale preference alone must not opt a user back in.
        wanted &= granted;
        break;
    case SETUP_TOGGLE:
        if (!granted) flags |= SETUP_PROMPT;
        wanted = !granted || !wanted;
        break;
    case SETUP_CHECK:
        // Preserve a pending request on denial or a return via Back.
        break;
    default:
        return 0;
    }
    if (wanted) flags |= SETUP_WANTED;
    if (wanted && granted) flags |= SETUP_GRANTED;
    return flags;
}

void control_setup_state(uint8_t out[4], int event, bool enable, bool enabled, bool wanted, bool granted) {
    int result = control_setup(event,enable,enabled,wanted,granted);
    out[0] = port_controls_setup_enabled(result);
    out[1] = port_controls_setup_pending(result);
    out[2] = port_controls_setup_granted(result);
    out[3] = (result & SETUP_PROMPT) != 0;
}

// This switch interpolates unpremultiplied ARGB channels, including the
// translucent off state. Truncate each channel before packing the result.
static uint32_t mix(uint32_t off, uint32_t on, float progress) {
    uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        int a = (off >> shift) & 255, b = (on >> shift) & 255;
        result |= (uint32_t)(a + (b - a) * progress) << shift;
    }
    return result;
}

struct control_switch control_switch_frame(int width, int height, float density,
                                           bool dark, bool rtl, float start, bool on, float fraction) {
    float progress = start + ((on ? 1.f : 0.f) - start) * fminf(1, fmaxf(0, fraction));
    progress = fminf(1, fmaxf(0, progress));
    uint32_t track = mix(dark ? 0x33ffffffu : 0x1a000000u,
                         dark ? 0xff30d158u : 0xff34c759u, progress);
    // Match individually rounded Android dimensions. The nominal thumb is
    // 35 x 22 dp inside a 60 x 26 dp track, with two dp on every edge.
    float w = fmaxf(0, width), h = fmaxf(0, height);
    float pad = fminf(fminf(w, h) * .5f, fmaxf(0, roundf(2 * density)));
    float size = fminf(w - 2 * pad, fmaxf(0, roundf(35 * density)));
    float left = pad + (w - 2 * pad - size) * (rtl ? 1 - progress : progress);
    return (struct control_switch){track, progress, left, pad, left + size, h - pad};
}

void control_slides(void *rows, int count, float density, bool dark) {
    static_assert(sizeof(struct control_slide)==24 && sizeof(struct control_switch)==24);
    unsigned char *ptr = rows;
    for (int i=0; i<count; ++i) {
        struct control_slide s;
        memcpy(&s,ptr,sizeof s);
        struct control_switch result = control_switch_frame(s.width,s.height,density,dark,
                                                           s.rtl,s.start,s.on,s.fraction);
        memcpy(ptr,&result,sizeof result);
        ptr += sizeof result;
    }
}

struct control_style control_style(float density, int width, bool dark, int ink) {
    return (struct control_style){control_options(density,width), port_control_style_accent(dark),
        port_control_style_ripple(dark), port_control_style_stroke(dark), port_control_style_hint(dark), port_control_style_note(dark), port_control_style_arrow(true,ink), port_control_style_arrow(false,ink)};
}

void control_style_words(int32_t out[CONTROL_STYLE_WORDS], float density, int width, bool dark, int ink) {
    struct control_style style = control_style(density,width,dark,ink);
    int32_t raw[24];
    static_assert(sizeof raw == sizeof style);
    memcpy(raw,&style,sizeof raw);
    // Emit each row in View setter order, including the common paddings.
    int at = 0;
    for (int i=0; i<8; i+=4) {
        out[at++] = raw[i];
        out[at++] = style.metrics.start;
        out[at++] = raw[port_offset_1(i)];
        out[at++] = raw[port_offset_2(i)];
        out[at++] = raw[port_offset_3(i)];
        out[at++] = style.metrics.vertical;
        out[at++] = style.metrics.gap;
    }
    out[at++] = style.metrics.symbol;
    memcpy(out+at,raw+12,10*sizeof *out);
    at += 10;
    // ControlSettings mark order, starting at BACK. CHECK uses the accent.
    out[at++] = raw[port_controls_arrow_ink_word(true)];
    out[at++] = raw[port_controls_arrow_ink_word(false)];
    static const uint32_t tiles[][2] = {
        {0xff52d7fb,0xff12aeed}, {0xff76b5ff,0xff375bef}, {0xffffbd62,0xffef9028},
        {0xffef7364,0xffeb4d3d}, {0xff5e99f5,0xff3377f6}, {0xff007aff,0xff007aff},
        {0xff41dd43,0xff24a126}
    };
    static_assert(27 + sizeof tiles/sizeof *out == CONTROL_MARKS);
    memcpy(out+at,tiles,sizeof tiles);
    // Each mark gets its final ink. Only the two directional marks can
    // mirror. The first three marks have no private icon or tile gradient.
    for (int index=0; index<10; ++index)
        out[CONTROL_MARKS+index]=port_cc_directional_mark(index) ? out[port_cc_arrow_ink_index(index)] :
                                 index==2 ? style.accent : -1;
    static constexpr int tick[]={20,2,3,10,8,15,18,5,7};
    static_assert(CONTROL_TICK+gnu_countof(tick)==CONTROL_TRANSFORMS);
    for (size_t i=0; i<gnu_countof(tick); ++i) out[CONTROL_TICK+i]=ga_dp(tick[i],density);
    // Match the fixed square layout params. Only Back and Next mirror.
    for (int i=0; i<10; ++i) {
        int side = i==0 ? ga_dp(40,density) : i==1 ? style.metrics.next :
                   i==2 ? style.metrics.check : style.metrics.symbol;
        float scale=side/30.f;
        float transform[]={scale,i==0 ? -1.f : 1.f,i==1 ? -1.f : 1.f,15.f};
        memcpy(out+CONTROL_TRANSFORMS+4*i,transform,sizeof transform);
    }
}

void control_switch_rows(int32_t *rows, int count, float density, bool dark) {
    for (int i=0; i<count; ++i, rows+=CONTROL_SLIDE_WORDS) {
        if (!rows[0]) continue;
        control_slides(rows+1,1,density,dark);
        rows[0] = 0;
    }
}

// Only the chosen translation crosses JNI. Keep the launcher locale and
// app sorting independent from this page's language and layout direction.
struct translation {
    const uint16_t *tag, *title, *enable, *customize, *background, *position, *editor,
        *other, *record, *language, *start, *vibration, *preview, *recorder, *back, *empty;
};
static const struct translation translations[] = {
    {u"en-US", u"Control Center", u"Enable Feature", u"Customize Control Center", u"Background",
            u"Position", u"Custom Controls", u"Other Settings", u"Choose Screen Record", u"Language",
            u"Allow Auto-start", u"Vibration", u"Preview", u"Default Recorder", u"Back", u"No apps available"},
    {u"vi-VN", u"Trung tâm điều khiển", u"Bật tính năng", u"Tùy chỉnh trung tâm điều khiển", u"Nền",
            u"Vị trí", u"Tùy chỉnh điều khiển", u"Cài đặt khác", u"Chọn ứng dụng ghi màn hình", u"Ngôn ngữ",
            u"Cho phép tự khởi động", u"Rung", u"Xem trước", u"Ứng dụng ghi mặc định", u"Quay lại", u"Không có ứng dụng"},
    {u"id-ID", u"Pusat Kontrol", u"Aktifkan fitur", u"Sesuaikan Pusat Kontrol", u"Latar belakang",
            u"Posisi", u"Sesuaikan kontrol", u"Pengaturan lain", u"Pilih perekam layar", u"Bahasa",
            u"Izinkan mulai otomatis", u"Getaran", u"Pratinjau", u"Perekam default", u"Kembali", u"Aplikasi tidak tersedia"},
    {u"ms-MY", u"Pusat Kawalan", u"Dayakan ciri", u"Sesuaikan Pusat Kawalan", u"Latar belakang",
            u"Kedudukan", u"Sesuaikan kawalan", u"Tetapan lain", u"Pilih perakam skrin", u"Bahasa",
            u"Benarkan mula automatik", u"Getaran", u"Pratonton", u"Perakam lalai", u"Kembali", u"Tiada aplikasi"},
    {u"th-TH", u"ศูนย์ควบคุม", u"เปิดใช้งาน", u"ปรับแต่งศูนย์ควบคุม", u"พื้นหลัง",
            u"ตำแหน่ง", u"ปรับแต่งตัวควบคุม", u"การตั้งค่าอื่น ๆ", u"เลือกแอปบันทึกหน้าจอ", u"ภาษา",
            u"อนุญาตให้เริ่มอัตโนมัติ", u"การสั่น", u"ดูตัวอย่าง", u"แอปบันทึกเริ่มต้น", u"ย้อนกลับ", u"ไม่มีแอปที่ใช้ได้"},
    {u"ja-JP", u"コントロールセンター", u"機能を有効にする", u"コントロールセンターをカスタマイズ", u"背景",
            u"位置", u"コントロールを編集", u"その他の設定", u"画面収録アプリを選択", u"言語",
            u"自動起動を許可", u"振動", u"プレビュー", u"標準の録画アプリ", u"戻る", u"利用できるアプリがありません"},
    {u"de-DE", u"Kontrollzentrum", u"Funktion aktivieren", u"Kontrollzentrum anpassen", u"Hintergrund",
            u"Position", u"Steuerelemente anpassen", u"Weitere Einstellungen", u"Bildschirmrekorder wählen", u"Sprache",
            u"Autostart erlauben", u"Vibration", u"Vorschau", u"Standardrekorder", u"Zurück", u"Keine Apps verfügbar"},
    {u"fr-FR", u"Centre de contrôle", u"Activer la fonction", u"Personnaliser le centre de contrôle", u"Arrière-plan",
            u"Position", u"Modifier les commandes", u"Autres réglages", u"Choisir un enregistreur d’écran", u"Langue",
            u"Autoriser le démarrage automatique", u"Vibration", u"Aperçu", u"Enregistreur par défaut", u"Retour", u"Aucune application"},
    {u"hi-IN", u"नियंत्रण केंद्र", u"सुविधा चालू करें", u"नियंत्रण केंद्र बदलें", u"बैकग्राउंड",
            u"स्थान", u"कंट्रोल बदलें", u"अन्य सेटिंग", u"स्क्रीन रिकॉर्डर चुनें", u"भाषा",
            u"अपने आप शुरू होने दें", u"कंपन", u"झलक", u"डिफ़ॉल्ट रिकॉर्डर", u"वापस", u"कोई ऐप उपलब्ध नहीं है"},
    {u"pt-PT", u"Central de controlo", u"Ativar funcionalidade", u"Personalizar a central de controlo", u"Fundo",
            u"Posição", u"Editar controlos", u"Outras definições", u"Escolher gravador de ecrã", u"Idioma",
            u"Permitir início automático", u"Vibração", u"Pré-visualizar", u"Gravador predefinido", u"Voltar", u"Sem aplicações disponíveis"},
    {u"fa-IR", u"مرکز کنترل", u"فعال‌سازی", u"شخصی‌سازی مرکز کنترل", u"پس‌زمینه",
            u"موقعیت", u"ویرایش کنترل‌ها", u"سایر تنظیمات", u"انتخاب ضبط‌کننده صفحه", u"زبان",
            u"اجازه شروع خودکار", u"لرزش", u"پیش‌نمایش", u"ضبط‌کننده پیش‌فرض", u"بازگشت", u"برنامه‌ای یافت نشد"},
    {u"ar-SA", u"مركز التحكم", u"تفعيل الميزة", u"تخصيص مركز التحكم", u"الخلفية",
            u"الموضع", u"تعديل عناصر التحكم", u"إعدادات أخرى", u"اختيار مسجل الشاشة", u"اللغة",
            u"السماح بالتشغيل التلقائي", u"الاهتزاز", u"معاينة", u"المسجل الافتراضي", u"رجوع", u"لا توجد تطبيقات متاحة"},
    {u"ko-KR", u"제어 센터", u"기능 활성화", u"제어 센터 사용자화", u"배경",
            u"위치", u"제어 항목 편집", u"기타 설정", u"화면 녹화 앱 선택", u"언어",
            u"자동 시작 허용", u"진동", u"미리보기", u"기본 녹화 앱", u"뒤로", u"사용 가능한 앱 없음"},
    {u"ru-RU", u"Пункт управления", u"Включить", u"Настроить пункт управления", u"Фон",
            u"Расположение", u"Редактор кнопок", u"Другие настройки", u"Выбор записи экрана", u"Язык",
            u"Разрешить автозапуск", u"Вибрация", u"Предпросмотр", u"Запись по умолчанию", u"Назад", u"Приложений нет"},
    {u"tr-TR", u"Denetim Merkezi", u"Özelliği aç", u"Denetim Merkezi’ni özelleştir", u"Arka plan",
            u"Konum", u"Denetimleri düzenle", u"Diğer ayarlar", u"Ekran kaydediciyi seç", u"Dil",
            u"Otomatik başlatmaya izin ver", u"Titreşim", u"Önizleme", u"Varsayılan kaydedici", u"Geri", u"Uygulama yok"},
    {u"fil-PH", u"Control Center", u"Paganahin", u"I-customize ang Control Center", u"Background",
            u"Posisyon", u"Mga kontrol", u"Iba pang setting", u"Pumili ng recorder", u"Wika",
            u"Payagan ang awtomatikong pagsisimula", u"Pag-vibrate", u"Preview", u"Default na recorder", u"Bumalik", u"Walang app"},
    {u"my-MM", u"ထိန်းချုပ်ရေးစင်တာ", u"ဖွင့်ရန်", u"စိတ်ကြိုက်ပြင်ရန်", u"နောက်ခံ",
            u"နေရာ", u"ခလုတ်များ", u"အခြားဆက်တင်များ", u"မှတ်တမ်းတင်အက်ပ် ရွေးရန်", u"ဘာသာစကား",
            u"အလိုအလျောက်စတင်ခွင့်", u"တုန်ခါမှု", u"အစမ်းကြည့်ရန်", u"မူလမှတ်တမ်းတင်အက်ပ်", u"နောက်သို့", u"အက်ပ်မရှိပါ"},
    {u"km-KH", u"មជ្ឈមណ្ឌលបញ្ជា", u"បើកមុខងារ", u"ប្ដូរតាមចិត្ត", u"ផ្ទៃខាងក្រោយ",
            u"ទីតាំង", u"ប៊ូតុងបញ្ជា", u"ការកំណត់ផ្សេងៗ", u"ជ្រើសកម្មវិធីថតអេក្រង់", u"ភាសា",
            u"អនុញ្ញាតឱ្យចាប់ផ្តើមស្វ័យប្រវត្តិ", u"រំញ័រ", u"មើលជាមុន", u"កម្មវិធីថតលំនាំដើម", u"ត្រឡប់", u"គ្មានកម្មវិធី"},
    {u"sw-KE", u"Kituo cha udhibiti", u"Washa", u"Geuza kituo kukufaa", u"Mandhari",
            u"Nafasi", u"Vidhibiti", u"Mipangilio mingine", u"Chagua kinasa skrini", u"Lugha",
            u"Ruhusu kuanza kiotomatiki", u"Mtetemo", u"Onyesho", u"Kinasa chaguomsingi", u"Rudi", u"Hakuna programu"},
    {u"ur-PK", u"کنٹرول سینٹر", u"فعال کریں", u"کنٹرول سینٹر ترتیب دیں", u"پس منظر",
            u"مقام", u"کنٹرولز", u"دیگر ترتیبات", u"اسکرین ریکارڈر منتخب کریں", u"زبان",
            u"خودکار آغاز کی اجازت", u"وائبریشن", u"پیش منظر", u"ڈیفالٹ ریکارڈر", u"واپس", u"کوئی ایپ نہیں"},
    {u"bn-BD", u"কন্ট্রোল সেন্টার", u"চালু করুন", u"কন্ট্রোল সেন্টার সাজান", u"পটভূমি",
            u"অবস্থান", u"নিয়ন্ত্রণ সম্পাদনা", u"অন্যান্য সেটিংস", u"স্ক্রিন রেকর্ডার বেছে নিন", u"ভাষা",
            u"নিজে থেকে চালুর অনুমতি", u"কম্পন", u"প্রিভিউ", u"ডিফল্ট রেকর্ডার", u"ফিরুন", u"কোনও অ্যাপ নেই"},
    {u"es-ES", u"Centro de control", u"Activar función", u"Personalizar el centro de control", u"Fondo",
            u"Posición", u"Editar controles", u"Otros ajustes", u"Elegir grabadora de pantalla", u"Idioma",
            u"Permitir inicio automático", u"Vibración", u"Vista previa", u"Grabadora predeterminada", u"Atrás", u"No hay aplicaciones"},
};

// Labels are single lines. NewString accepts the exact UTF-16 units,
// including the surrogate pairs used in regional indicator flags.
static int append(uint16_t *text, int at, int capacity, const uint16_t *label) {
    if (at < 0 || !label) return -1;
    if (at) {
        if (at >= capacity) return -1;
        text[at++] = '\n';
    }
    while (*label) {
        if (at >= capacity) return -1;
        text[at++] = *label++;
    }
    return at;
}

static const struct translation *translation(const uint16_t *language, int length) {
    if (!language || (length != 2 && length != 3)) return translations;
    // Android releases differ on the canonical ISO code for Indonesian.
    if (length == 2 && language[0] == 'i' && language[1] == 'n') language = u"id";
    for (size_t i = 0; i < gnu_countof(translations); ++i) {
        const uint16_t *tag = translations[i].tag;
        if (tag[length] == '-' && !memcmp(tag, language, length * sizeof *language))
            return translations + i;
    }
    return translations;
}

int control_menu(uint16_t text[CONTROL_MENU_CHARS], int32_t rows[CONTROL_MENU_ROWS],
                 const uint16_t *language, int length) {
    const struct translation *t = translation(language, length);
    const uint16_t *common[] = {t->tag, t->title, t->enable, t->preview, t->recorder, t->back, t->empty};
    const struct { int icon; const uint16_t *label; } menu[] = {
        {CONTROL_GROUP, t->customize}, {CONTROL_BACKGROUND, t->background},
        {CONTROL_POSITION, t->position}, {CONTROL_EDITOR, t->editor},
        {CONTROL_GROUP, t->other}, {CONTROL_RECORD, t->record},
        {CONTROL_LANGUAGE, t->language}, {CONTROL_START, t->start},
        {CONTROL_VIBRATE, t->vibration}
    };
    static_assert(gnu_countof(menu) == CONTROL_MENU_ROWS && gnu_countof(common) == 7);
    int at = 0;
    for (size_t i = 0; i < gnu_countof(common); ++i)
        at = append(text, at, CONTROL_MENU_CHARS, common[i]);
    for (size_t i = 0; i < gnu_countof(menu); ++i) {
        rows[i] = menu[i].icon;
        at = append(text, at, CONTROL_MENU_CHARS, menu[i].label);
    }
    return at;
}

int control_languages(uint16_t text[CONTROL_LANGUAGE_CHARS]) {
    int at = 0;
    for (size_t i = 0; i < gnu_countof(translations); ++i) {
        const uint16_t *tag = translations[i].tag;
        const uint16_t *region = tag + (tag[2] == '-' ? 3 : 4);
        uint16_t flag[] = {0xd83c, 0xdde6 + region[0] - 'A', 0xd83c, 0xdde6 + region[1] - 'A',
                           ' ', ' ', ' ', ' ', 0};
        at = append(text, at, CONTROL_LANGUAGE_CHARS, tag);
        at = append(text, at, CONTROL_LANGUAGE_CHARS, flag);
    }
    return at;
}
