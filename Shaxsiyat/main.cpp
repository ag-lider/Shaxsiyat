#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QStackedWidget>
#include <QRadioButton>
#include <QButtonGroup>
#include <QMap>
#include <QVector>
#include <QMessageBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QClipboard>
#include <QDialog>
#include <QFrame>
#include <QTextDocument>
#include <vector>
#include <string>
#include "scoring.h"   // result calculation (plain C++, tested in test_scoring.cpp)

// 1. Structure to hold personality questions with trait metrics
struct Question {
    QString text;
    QString trait;    // "EI", "SN", "TF", "JP"
    bool isPositive;  
};

// 2. Visual card component wrapper for a single question item row
class QuestionRow : public QWidget {
    Q_OBJECT
public:
    QButtonGroup *radioGroup;
    int questionGlobalIndex; // Tracks the absolute question number (0 to 99)
    
    QuestionRow(const QString &questionText, int globalIdx, QWidget *parent = nullptr) 
        : QWidget(parent), questionGlobalIndex(globalIdx) {
        
        setAttribute(Qt::WA_StyledBackground, true);
        setStyleSheet(
            "QuestionRow {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #E2E8F0;"
            "  border-radius: 12px;"
            "}"
        );
        
        QVBoxLayout *rowLayout = new QVBoxLayout(this);
        rowLayout->setContentsMargins(20, 20, 20, 20);
        rowLayout->setSpacing(18);

        // Display 1-based question number for clear human readability
        QLabel *lblQuestion = new QLabel(QString("%1. %2").arg(globalIdx + 1).arg(questionText), this);
        lblQuestion->setStyleSheet("font-size: 18px; font-weight: 600; color: #1E293B; font-family: 'Segoe UI';");
        lblQuestion->setWordWrap(true);
        rowLayout->addWidget(lblQuestion);

        QHBoxLayout *optionsLayout = new QHBoxLayout();
        optionsLayout->setAlignment(Qt::AlignCenter);
        optionsLayout->setSpacing(14);

        QLabel *lblAgree = new QLabel("Qo'shilaman", this);
        lblAgree->setStyleSheet("font-size: 13px; color: #10B981; font-weight: 700; font-family: 'Segoe UI';");
        optionsLayout->addWidget(lblAgree);

        radioGroup = new QButtonGroup(this);
        
        QVector<int> sizes = {38, 30, 22, 16, 22, 30, 38};
        QVector<QString> colors = {"#10B981", "#10B981", "#10B981", "#94A3B8", "#8B5CF6", "#8B5CF6", "#8B5CF6"};
        QVector<QString> tooltips = {
            "To'liq qo'shilaman", "Qo'shilaman", "Qisman qo'shilaman",
            "Bilmadim / Unchalik aniq fikrda emasman",
            "Qisman qo'shilmayman", "Qo'shilmayman", "To'liq qo'shilmayman"
        };

        for (int i = 0; i < 7; ++i) {
            QRadioButton *radio = new QRadioButton(this);
            radioGroup->addButton(radio, i); // FIX: IDs 0..6 (left = strongly agree). Old IDs -3..+3 had -1, which Qt uses for "nothing selected"
            radio->setToolTip(tooltips[i]);
            radio->setCursor(Qt::PointingHandCursor);
            
            int s = sizes[i];
            int pad = (46 - s) / 2;
            
            QString style = QString(
                "QRadioButton {"
                "  padding-left: %1px; padding-right: %1px; background: transparent;"
                "}"
                "QRadioButton::indicator {"
                "  width: %2px; height: %2px; border-radius: %3px; border: 3px solid %4; background-color: #FFFFFF;"
                "}"
                "QRadioButton::indicator:hover {"
                "  width: %5px; height: %5px; border-radius: %6px; border: 3px solid %4; background-color: #F8FAFC;"
                "}"
                "QRadioButton::indicator:checked {"
                "  background-color: %4;"
                "}"
            ).arg(pad).arg(s).arg(s / 2).arg(colors[i]).arg(s + 4).arg((s + 4) / 2);
            
            radio->setStyleSheet(style);
            optionsLayout->addWidget(radio);
        }

        QLabel *lblDisagree = new QLabel("Qo'shilmayman", this);
        lblDisagree->setStyleSheet("font-size: 13px; color: #8B5CF6; font-weight: 700; font-family: 'Segoe UI';");
        optionsLayout->addWidget(lblDisagree);

        rowLayout->addLayout(optionsLayout);
    }
};
// 3. Main Application Controller Class
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr) : QMainWindow(parent) {
        setWindowTitle("Shaxsiyat - Uzbek Personality Test");
        resize(1020, 760); // Slightly expanded to fit the map layout perfectly
        setStyleSheet("QMainWindow { background-color: #F8FAFC; }");

        // Initialize master answer registry tracker with 100 empty placeholder markers (-4 means unanswered)
        masterAnswersRegistry.fill(-4, 100);

        loadQuestions();
        loadRemainingQuestions();

        stackedWidget = new QStackedWidget(this);
        setCentralWidget(stackedWidget);

        createMainMenu();
        createInstructionScreen();
        createTestScreen();
        createGuideScreen();
    }

private:
    QStackedWidget *stackedWidget;
    QVector<Question> questions;
    QVector<QuestionRow*> activeRows;
    
    // Master linear index tracking arrays replacing old history chunks
    QVector<int> masterAnswersRegistry; 
    int currentPageIndex = 0;
    const int questionsPerPage = 5;

    QLabel *pageProgressLabel;
    QVBoxLayout *questionsContainerLayout;
    QScrollArea *scrollArea;

    QLabel *lblResultType;
    QLabel *lblResultDesc;

    ScoreResult lastScore;   // sums and percentages of the last finished test

    void loadQuestions() {
        questions = {
            {"Siz har doim osonlik bilan yangi do'stlar orttirasiz.", "EI", true},
            {"Siz doimo yangi va noodatiy g'oyalarni o'rganishni yoqtirasiz.", "SN", true},
            {"Siz qaror qabul qilishda his-tuyg'ularga emas, faqat faktlarga tayanasiz.", "TF", true},   // FIX: was "EI", false
            {"Ishlarni oldindan rejalashtirishdan ko'ra, vaziyatga qarab ish tutishni yoqtirasiz.", "JP", false},   // FIX: was "SN"
            {"Odamlar ko'p yig'ilgan davralarda o'zingizni juda erkin his qilasiz.", "EI", true},
            {"Kitob o'qish yoki xayol surishdan ko'ra, amaliy ishlar bilan shug'ullanishni afzal ko'rasiz.", "SN", false},
            {"Siz kunlik rejalaringiz va qoidalaringizga qat'iy amal qilasiz.", "JP", true},   // FIX: was "SN"
            {"Boshqa odamlarning kayfiyati va his-tuyg'ularini tezda sezasiz.", "TF", false},   // FIX: was "EI", true
            {"Uzoq vaqt yolg'iz qolib dam olish sizga yangi kuch bag'ishlaydi.", "EI", false},
            {"Kelajakda nimalar bo'lishi mumkinligi haqidagi xayollar sizni qiziqtiradi.", "SN", true},
            {"Bahslashayotgan odamlarga haqiqatni aytish, ularning ko'nglini avaylashdan muhimroq.", "TF", true},
            {"Siz uchun aniq jadval asosida ishlash har doim qulayroq.", "JP", true},
            {"Siz boshqalarga hamdardlik bildirishdan ko'ra, ularning muammosiga mantiqiy yechim izlaysiz.", "TF", true},
            {"Xonangiz yoki ish joyingiz har doim juda tartibli saqlanadi.", "JP", true},
            {"Kino yoki ta'sirli voqealarni ko'rganda ko'pincha ko'zingizga yosh keladi.", "TF", false},
            {"Oxirgi daqiqada rejalarni o'zgartirish sizga hech qanday noqulaylik tug'dirmaydi.", "JP", false},
            {"Siz har bir ishni muddatidan (deadline) ancha oldin yakunlashni afzal ko'rasiz.", "JP", true},
            {"Haq bo'lsangiz ham, janjal yoki kelishmovchilikdan qochish uchun yon bosasiz.", "TF", false},
            {"Siz reja tuzishni va unga amal qilishni erkinlikni cheklash deb hisoblaysiz.", "JP", false},
            {"Qiyin vaziyatlarda his-tuyg'ularingizni osongina nazorat qila olasiz.", "TF", true},
            // --- Extraversion vs Introversion (EI) & Sensing vs Intuition (SN) ---
            {"Yangi odamlar bilan suhbat boshlash siz uchun juda oson kechadi.", "EI", true},
            {"G'oyalar ustida ishlash muloqot qilishdan ko'ra ko'proq zavq beradi.", "EI", false},
            {"Odamlar sizni og'ir-bosiq va sirli shaxs deb hisoblashadi.", "EI", false},
            {"Bir vaqtning o'zida bir nechta loyiha yoki ishni boshqarishni yoqtirasiz.", "JP", false},
            {"Har qanday topshiriqning amaliy foydasi siz uchun birinchi o'rinda turadi.", "SN", false},
            {"Siz har qanday strategik o'yinlarda reja asosida harakat qilasiz.", "JP", true},
            {"Yangi joylarga borganda aniq xarita va rejasiz sayohat qilishni yoqtirasiz.", "JP", false},
            {"Boshqalar sizni juda hisobli va sovuqqon inson deb o'ylashadi.", "TF", true},
            {"Do'stlaringiz muammoga duch kelganda ularga birinchi navbatda hissiy dalda berasiz.", "TF", false},
            {"Siz ko'proq real faktlarga ishonasiz, mavhum nazariyalarga emas.", "SN", false},
            {"Kitoblar yoki maqolalardagi yashirin ma'nolarni izlashni yoqtirasiz.", "SN", true},
            {"Diqqat markazida bo'lish sizga har doim qo'shimcha energiya beradi.", "EI", true},
            {"Katta shovqinli tadbirlardan ko'ra uyda tinch o'tirishni afzal ko'rasiz.", "EI", false},
            {"Siz uchun har bir narsaning o'z tartibi va qonun-qoidasi bo'lishi shart.", "JP", true},
            {"Kutilmagan sovg'alar va kutilmagan sarguzashtlarni juda yoqtirasiz.", "JP", false},
            {"Qaror qabul qilayotganda boshqa odamlarga qanday ta'sir qilishini o'ylaysiz.", "TF", false},
            {"Siz odamlarga nisbatan adolatli bo'lishni, ularga shunchaki mehribon bo'lishdan ustun qo'yasiz.", "TF", true},
            {"Siz xayolparast emas, ko'proq real hayot bilan yashaydigan amaliyotchisiz.", "SN", false},
            {"Gohida kelajak to'g'risida juda noodatiy va g'alati g'oyalar o'ylab topasiz.", "SN", true},
            {"Siz notanish davralarda ham tezda yetakchilikni qo'lga ola olasiz.", "EI", true},
            {"Yangi tanishgan odamga birinchi bo'lib gapirish siz uchun qiyin kechadi.", "EI", false},
            {"Har qanday ishni oxirgi muddatga (deadline) taqab bajarish sizga odatiy hol.", "JP", false},
            {"Siz rejalashtirilgan uchrashuvlarga hech qachon kechikmaysiz.", "JP", true},
            {"Siz insonlarning xatolarini kechirishdan ko'ra, ularni tahlil qilishni afzal ko'rasiz.", "TF", true},
            {"Yaqin do'stlaringiz sizni juda rahmdil va mehribon deb ta'riflashadi.", "TF", false},

            // --- Thinking vs Feeling (TF) & Judging vs Perceiving (JP) ---
            {"Siz narsalarning hozirgi holatiga e'tibor berasiz, kelajakdagi imkoniyatlarga emas.", "SN", false},
            {"Yangi va murakkab loyihalar ustida bosh qotirish sizni ilhomlantiradi.", "SN", true},
            {"Siz ijtimoiy tarmoqlarda juda faolsiz va ko'p muloqot qilasiz.", "EI", true},
            {"Kun bo'yi hech kim bilan gaplashmaslik sizni mutlaqo charchatmaydi.", "EI", false},
            {"Siz har bir topshiriqni qadam-baqadam, yo'riqnoma asosida bajarasiz.", "SN", false},
            {"Siz jamoaviy ishlarda hamma bilan fikr almashishni yoqtirasiz.", "EI", true},
            {"Muammolarni yolg'iz o'ylanib yechish sizga ko'proq yoqadi.", "EI", false},
            {"Siz hayotda maqsadlaringiz aniq belgilangan jadvallar bilan yashaysiz.", "JP", true},
            {"Rejalashtirilmagan sayohatlar sizga katta zavq bag'ishlaydi.", "JP", false},
            {"Odamlar xafa bo'lsa ham, ularga kamchiliklarini ro'y-rost aytasiz.", "TF", true},
            {"Yaqinlaringizning ko'nglini og'ritmaslik uchun ba'zida yolg'on gapirasiz.", "TF", false},
            {"Siz faktlarga va aniq ko'z bilan ko'rib turgan narsalaringizga ishonasiz.", "SN", false},
            {"Sizni ko'proq falsafiy savollar va koinot sirlari qiziqtiradi.", "SN", true},
            {"Tug'ilgan kunlar yoki bayramlarda faol tashkilotchi bo'lishni yoqtirasiz.", "EI", true},
            {"Mehmonlar ko'p keladigan uylardan ko'ra tinch xonani afzal ko'rasiz.", "EI", false},
            {"Siz uchun berilgan va'dalar va qonunlar har qanday narsadan ustun turadi.", "JP", true},
            {"Vaziyatga qarab qoidalarni o'zgartirishni normal holat deb bilasiz.", "JP", false},
            {"Siz har bir loyihaning faqat moddiy foydasiga e'tibor qaratasiz.", "SN", false},
            {"Siz san'at asarlaridagi yashirin ma'no va tuyg'ularni tezda tushunasiz.", "SN", true},
            {"Notanishlar orasida ham o'z fikringizni tortinmay ochiq aytasiz.", "EI", true},
            {"Ko'pchilik oldida gapirish to'g'ri kelsa, yuragingiz tez urib ketadi.", "EI", false},
            {"Siz har doim sumkangiz yoki cho'ntagingizdagi narsalarni tartiblab yurasiz.", "JP", true},
            {"Sizda rejasiz, shunchaki dam olib o'tirish kunlari ko'p bo'ladi.", "JP", false},
            {"Siz ishda hamkor tanlashda uning mahoratiga qaraysiz, xarakteriga emas.", "TF", true},
            {"Siz do'st tanlashda uning samimiyati va mehribonligiga katta e'tibor berasiz.", "TF", false}
        };
    }
    void loadRemainingQuestions() {
        // Appending the final 30 matrix core registry question rows
        questions.append({
            {"Siz aniq raqamlar va jadvallar bilan ishlashni afzal ko'rasiz.", "SN", false},
            {"Siz xayoliy hikoyalar yoki ertaklar to'qishni juda yoqtirasiz.", "SN", true},
            {"Siz har doim uchrashuv joyiga belgilangan vaqtdan oldinroq yetib borasiz.", "JP", true},
            {"Vaqt masalasida juda erkinsiz, kechikishlarni katta fojia deb bilmaysiz.", "JP", false},
            {"Siz qaror qabul qilishda faqat sovuqqon mantiqqa tayanasiz.", "TF", true},
            {"Siz insonlurlar o'rtasidagi nizolarni his-tuyg'ularni tushunish orqali hal qilasiz.", "TF", false},
            {"Siz har doim narsalarning tashqi ko'rinishiga va amaliy holatiga e'tibor berasiz.", "SN", false},
            {"Siz ramzlar, metaforalar va yashirin ma'nolarni tahlil qilishni yoqtirasiz.", "SN", true},
            {"Siz bayram va kechalarda hamisha odamlar bilan faol muloqotda bo'lasiz.", "EI", true},
            {"Siz suhbatdoshlar ko'p bo'lgan joylardan ko'ra tinchroq burchakni tanlaysiz.", "EI", false},
            {"Siz uzoq muddatli rejalaringizni kalendarda kunma-kun belgilab borasiz.", "JP", true},
            {"Siz kutilmagan voqealar va rejalarning o'zgarishidan zavq olasiz.", "JP", false},
            {"Siz birinchi navbatda foydali natijalarni ko'rishni xohlaysiz.", "SN", false},
            {"Siz yangi texnologiyalar va kelajak mo''jizalari haqida o'ylashni yoqtirasiz.", "SN", true},
            {"Siz yangi jamoaga qo'shilganda hammani birlashtirishga harakat qilasiz.", "EI", true},
            {"Siz o'z fikrlaringizni ichingizda saqlashni va yolg'iz ishlashni afzal ko'rasiz.", "EI", false},
            {"Siz uchun har qanday topshiriqning aniq bajarilish muddati (deadline) muqaddasdir.", "JP", true},
            {"Siz ishni qachon tugatishni vaziyatga qarab o'zingiz belgilashni xohlaysiz.", "JP", false},
            {"Siz adolat va qonun-qoidalarni buzgan odamlarni qattiq qoralaysiz.", "TF", true},
            {"Siz muammoli vaziyatlarda odamlarga hamdard bo'lib, ularni ruhan qo'llaysiz.", "TF", false},
            {"Siz narsalarni qanday bo'lsa, shundayligicha qabul qiladigan realist insonsiz.", "SN", false},
            {"Siz doimo hayotning chuqurroq va falsafiy ma'nosi ustida bosh qotirasiz.", "SN", true},
            {"Siz doimo do'stlaringiz davrasida quvnoq yetakchi bo'lishga intilasiz.", "EI", true},
            {"Siz jiddiy mavzularda gaplashgandan ko'ra ko'proq tinglashni afzal ko'rasiz.", "EI", false},
            {"Siz uyingizdagi barcha jihozlar va kiyimlarni ma'lum tartibda saqlaysiz.", "JP", true},
            {"Siz uchun tartibsizlik va rejasizlik hech qanday noqulaylik tug'dirmaydi.", "JP", false},
            {"Siz hissiyotlarga berilmasdan, har qanday vaziyatni xolis baholaysiz.", "TF", true},
            {"Siz yaqinlaringizning tinchligi uchun o'z manfaatlaringizdan voz kecha olasiz.", "TF", false},
            {"Siz har bir masalani oldindan puxta rejalashtirib, keyin qaror qabul qilasiz.", "JP", true},
            {"Siz doimo hayotning kutilmagan va qiziqarli burilishlariga tayyor turasiz.", "JP", false}
        });
    }

    void createMainMenu() {
        QWidget *menuWidget = new QWidget();
        menuWidget->setStyleSheet("background-color: #F8FAFC;");
        QVBoxLayout *layout = new QVBoxLayout(menuWidget);
        layout->setAlignment(Qt::AlignCenter);
        layout->setSpacing(20);

        QLabel *titleLabel = new QLabel("✨ Shaxsiyat ✨", this);
        titleLabel->setStyleSheet("font-size: 48px; font-weight: 800; color: #1E293B; font-family: 'Segoe UI';");
        layout->addWidget(titleLabel);
        
        QLabel *subtitleLabel = new QLabel("O'z shaxsiyatingizni va kuchli tomonlaringizni oson aniqlang", this);
        subtitleLabel->setStyleSheet("font-size: 16px; color: #64748B; font-family: 'Segoe UI'; font-weight: 500; margin-bottom: 25px;");
        layout->addWidget(subtitleLabel);

        QPushButton *btnStartTest = new QPushButton("🚀 Testni boshlash", this);
        btnStartTest->setFixedSize(350, 60);
        btnStartTest->setCursor(Qt::PointingHandCursor);
        btnStartTest->setStyleSheet(
            "QPushButton { font-size: 17px; font-weight: bold; background-color: #3B82F6; color: white; border-radius: 30px; font-family: 'Segoe UI'; }"
            "QPushButton:hover { background-color: #2563EB; }"
        );
        layout->addWidget(btnStartTest);

        QPushButton *btnAboutTypes = new QPushButton("📚 Testlar haqida ma'lumot", this);
        btnAboutTypes->setFixedSize(350, 60);
        btnAboutTypes->setCursor(Qt::PointingHandCursor);
        btnAboutTypes->setStyleSheet(
            "QPushButton { font-size: 16px; font-weight: 600; background-color: #FFFFFF; color: #475569; border: 2px solid #E2E8F0; border-radius: 30px; font-family: 'Segoe UI'; }"
            "QPushButton:hover { background-color: #F8FAFC; border-color: #CBD5E1; }"
        );
        layout->addWidget(btnAboutTypes);

        connect(btnStartTest, &QPushButton::clicked, this, [this]() {
            // Setup full load sequence call maps safely on entry initialization
            if (questions.size() == 70) { loadRemainingQuestions(); }
            stackedWidget->setCurrentIndex(1);
        });

        connect(btnAboutTypes, &QPushButton::clicked, this, [this]() {
            stackedWidget->setCurrentIndex(3);
        });

        stackedWidget->addWidget(menuWidget);
    }

    void createInstructionScreen() {
        QWidget *instructionWidget = new QWidget();
        instructionWidget->setStyleSheet("background-color: #F8FAFC;");
        QVBoxLayout *layout = new QVBoxLayout(instructionWidget);
        layout->setContentsMargins(60, 40, 60, 40);
        layout->setSpacing(25);

        QLabel *lblTitle = new QLabel("📋 Test Qoidalari va Ko'rsatmalari", this);
        lblTitle->setStyleSheet("font-size: 30px; font-weight: 800; color: #1E293B; font-family: 'Segoe UI';");
        lblTitle->setAlignment(Qt::AlignCenter);
        layout->addWidget(lblTitle);

        QWidget *cardWidget = new QWidget(this);
        cardWidget->setStyleSheet("background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 12px;");
        QVBoxLayout *cardLayout = new QVBoxLayout(cardWidget);
        cardLayout->setContentsMargins(35, 30, 35, 30);

        QLabel *lblExplanation = new QLabel(this);
        lblExplanation->setWordWrap(true);
        lblExplanation->setStyleSheet("font-size: 16px; color: #334155; line-height: 28px; font-family: 'Segoe UI';");
        
        QString text = 
            "Har bir savol uchun sizga <b>7 ta doira</b> taqdim etiladi:<br><br>"
            "🟢 <b>Yashil doiralar (Chapda):</b> Fikrga qo'shilishingizni bildiradi. Doira qanchalik katta bo'lsa, xulosaga shunchalik qat'iy qo'shilasiz.<br><br>"
            "🟣 <b>Binafsharang doiralar (O'ngda):</b> Fikrga qo'shilmasligingizni anglatadi. Katta doira mutloq norozilik belgisidir.<br><br>"
            "⚪ <b>O'rtadagi kichik kulrang doira:</b> Neytral holat, ya'ni: <b>\"Bilmadim / Unchalik aniq fikrda emasman\"</b> degan ma'noni beradi.<br><br>"
            "💡 <i>Eslatma: Quyidagi yangi <b>\"Savollar xaritasi\"</b> tugmasi orqali istalgan raqamga bir zumda o'tishingiz mumkin!</i>";
        
        lblExplanation->setText(text);
        cardLayout->addWidget(lblExplanation);
        layout->addWidget(cardWidget);

        layout->addStretch();

        QPushButton *btnContinue = new QPushButton("Tushundim, boshlaymiz! ➔", this);
        btnContinue->setFixedSize(300, 54);
        btnContinue->setCursor(Qt::PointingHandCursor);
        btnContinue->setStyleSheet(
            "QPushButton { background-color: #10B981; color: white; font-size: 16px; font-weight: bold; border-radius: 27px; font-family: 'Segoe UI'; }"
            "QPushButton:hover { background-color: #059669; }"
        );
        layout->addWidget(btnContinue, 0, Qt::AlignCenter);

        connect(btnContinue, &QPushButton::clicked, this, [this]() {
            currentPageIndex = 0;
            masterAnswersRegistry.fill(-4, 100); // Fully clear matrix buffer logs on scratch entry
            displayPage();
            stackedWidget->setCurrentIndex(2); 
        });

        stackedWidget->addWidget(instructionWidget);
    }
    void createTestScreen() {
        QWidget *testWidget = new QWidget();
        testWidget->setStyleSheet("background-color: #F8FAFC;");
        QVBoxLayout *mainLayout = new QVBoxLayout(testWidget);
        mainLayout->setContentsMargins(40, 30, 40, 30);

        pageProgressLabel = new QLabel(this);
        pageProgressLabel->setStyleSheet("font-size: 16px; color: #475569; font-weight: bold; margin-bottom: 10px; font-family: 'Segoe UI';");
        pageProgressLabel->setAlignment(Qt::AlignCenter);
        mainLayout->addWidget(pageProgressLabel);

        scrollArea = new QScrollArea(this);
        scrollArea->setWidgetResizable(true);
        scrollArea->setFrameShape(QFrame::NoFrame);
        
        QWidget *scrollContent = new QWidget();
        scrollContent->setStyleSheet("background-color: #F8FAFC;");
        questionsContainerLayout = new QVBoxLayout(scrollContent);
        questionsContainerLayout->setSpacing(20); 
        questionsContainerLayout->setContentsMargins(0, 0, 0, 0);
        
        scrollArea->setWidget(scrollContent);
        mainLayout->addWidget(scrollArea);

        // Control Panel Footer Row Setup incorporating your structural map triggers
        QHBoxLayout *navLayout = new QHBoxLayout();
        
        QPushButton *btnBackMenu = new QPushButton("Bosh menyu", this);
        btnBackMenu->setFixedSize(130, 44);
        btnBackMenu->setCursor(Qt::PointingHandCursor);
        btnBackMenu->setStyleSheet("background-color: #64748B; color: white; border-radius: 22px; font-weight: bold; font-size: 14px; font-family: 'Segoe UI';");
        
        QPushButton *btnPrevPage = new QPushButton("⬅ Orqaga", this);
        btnPrevPage->setFixedSize(110, 44);
        btnPrevPage->setCursor(Qt::PointingHandCursor);
        btnPrevPage->setStyleSheet("background-color: #94A3B8; color: white; border-radius: 22px; font-weight: bold; font-size: 14px; font-family: 'Segoe UI';");

        // The brand new interactive structural popup dialog navigation dashboard button
        QPushButton *btnOpenMap = new QPushButton("📋 Savollar xaritasi", this);
        btnOpenMap->setFixedSize(170, 44);
        btnOpenMap->setCursor(Qt::PointingHandCursor);
        btnOpenMap->setStyleSheet("background-color: #9333EA; color: white; border-radius: 22px; font-weight: bold; font-size: 14px; font-family: 'Segoe UI';");

        QPushButton *btnNextPage = new QPushButton("Keyingisi ➔", this);
        btnNextPage->setFixedSize(130, 44);
        btnNextPage->setCursor(Qt::PointingHandCursor);
        btnNextPage->setStyleSheet("background-color: #3B82F6; color: white; border-radius: 22px; font-weight: bold; font-size: 14px; font-family: 'Segoe UI';");

        navLayout->addWidget(btnBackMenu);
        navLayout->addWidget(btnPrevPage);
        navLayout->addWidget(btnOpenMap); // Positioned safely inside center section
        navLayout->addStretch();
        navLayout->addWidget(btnNextPage);
        mainLayout->addLayout(navLayout);

        connect(btnBackMenu, &QPushButton::clicked, this, [this]() {
            saveCurrentPageAnswers(); // Cache active workspace profiles before moving
            stackedWidget->setCurrentIndex(0); 
        });

        connect(btnPrevPage, &QPushButton::clicked, this, &MainWindow::handlePrevPage);
        connect(btnOpenMap, &QPushButton::clicked, this, &MainWindow::handleOpenMapDialog);
        connect(btnNextPage, &QPushButton::clicked, this, &MainWindow::handleNextPage);

        stackedWidget->addWidget(testWidget);
    }

    // Explicitly serializes row selections into the centralized master vector array container
    void saveCurrentPageAnswers() {
        for (auto *row : activeRows) {
            int selectedId = row->radioGroup->checkedId();
            masterAnswersRegistry[row->questionGlobalIndex] =
                selectedId == -1 ? -4 : selectedId;
        }
    }
    void displayPage() {
        qDeleteAll(activeRows);
        activeRows.clear();

        int totalQuestions = questions.size();
        int totalPages = (totalQuestions + questionsPerPage - 1) / questionsPerPage;

        pageProgressLabel->setText(QString("Sahifa %1 / %2").arg(currentPageIndex + 1).arg(totalPages));

        int startIndex = currentPageIndex * questionsPerPage;
        int endIndex = qMin(startIndex + questionsPerPage, totalQuestions);

        for (int i = startIndex; i < endIndex; ++i) {
            // Instantiate with unique absolute sequence indexes (0 to 99)
            QuestionRow *row = new QuestionRow(questions[i].text, i, this);
            questionsContainerLayout->addWidget(row);
            activeRows.append(row);
            
            // Restore previous choice selections instantly from the central buffer mapping array
            int savedAnswerId = masterAnswersRegistry[i];
            if (savedAnswerId != -4) {
                if (auto *buttonToCheck = row->radioGroup->button(savedAnswerId)) {
                    buttonToCheck->setChecked(true);
                }
            }
        }
        scrollArea->verticalScrollBar()->setValue(0); 
    }

    void handlePrevPage() {
        saveCurrentPageAnswers(); // Preserve choices automatically
        if (currentPageIndex > 0) {
            currentPageIndex--;
            displayPage();
        } else {
            stackedWidget->setCurrentIndex(1); 
        }
    }

    void handleNextPage() {
        // Enforce comprehensive validation across current visible rows
        for (auto *row : activeRows) {
            if (row->radioGroup->checkedId() == -1) {
                QMessageBox::warning(this, "Diqqat", "Iltimos, davom etishdan oldin ushbu sahifadagi barcha savollarni belgilang!");
                return;
            }
        }

        saveCurrentPageAnswers(); // Cache elements into master registry database

        currentPageIndex++;
        int totalQuestions = questions.size();
        int totalPages = (totalQuestions + questionsPerPage - 1) / questionsPerPage;

        if (currentPageIndex < totalPages) {
            displayPage();
        } else {
            // Final completion step validation matrix verification check
            QVector<int> missingQuestions;
            for (int i = 0; i < totalQuestions; ++i) {
                if (masterAnswersRegistry[i] == -4) { missingQuestions.append(i + 1); }
            }

            // High visible warning alert banner highlighting exact missed rows across all pages
            if (!missingQuestions.isEmpty()) {
                QString warningMsg = "Testni yakunlash uchun barcha savollarga javob berishingiz shart!\n\nBelgilanmagan savollar raqamlari:\n";
                for (int i = 0; i < qMin(missingQuestions.size(), 15); ++i) {
                    warningMsg += QString("%1, ").arg(missingQuestions[i]);
                }
                if (missingQuestions.size() > 15) { warningMsg += "...va yana boshqalar."; }
                else { warningMsg.chop(2); } // Strip trailing comma safely

                QMessageBox::warning(this, "Tugallanmagan Test", warningMsg);
                handleOpenMapDialog(); // Helpfully pull open the map pop-up grid layout immediately
                return;
            }

            // Result calculation is done by calculateScore() in scoring.h (tested separately).
            std::vector<std::string> traitList;
            std::vector<bool> positiveList;
            std::vector<int> answerList;
            for (int i = 0; i < totalQuestions; ++i) {
                traitList.push_back(questions[i].trait.toStdString());
                positiveList.push_back(questions[i].isPositive);
                answerList.push_back(masterAnswersRegistry[i]);   // 0..6
            }
            lastScore = calculateScore(traitList, positiveList, answerList);
            const QString resultType = QString::fromStdString(lastScore.code);

            revealPersonalityResult(resultType);
        }
    }
    void handleOpenMapDialog() {
        saveCurrentPageAnswers(); 

        QDialog *mapDialog = new QDialog(this);
        mapDialog->setWindowTitle("📋 Savollar xaritasi");
        mapDialog->resize(520, 560);
        mapDialog->setStyleSheet("QDialog { background-color: #F8FAFC; }");

        QVBoxLayout *dialogLayout = new QVBoxLayout(mapDialog);
        dialogLayout->setContentsMargins(20, 20, 20, 20);
        dialogLayout->setSpacing(15);

        QLabel *lblMapTitle = new QLabel("Savollar xaritasi", mapDialog);
        lblMapTitle->setStyleSheet("font-size: 20px; font-weight: 800; color: #1E293B; font-family: 'Segoe UI';");
        lblMapTitle->setAlignment(Qt::AlignCenter);
        dialogLayout->addWidget(lblMapTitle);

        QLabel *lblLegend = new QLabel("🟢 - Belgilangan | ⚪ - Belgilanmagan", mapDialog);
        lblLegend->setStyleSheet("font-size: 13px; font-weight: 600; color: #64748B; font-family: 'Segoe UI';");
        lblLegend->setAlignment(Qt::AlignCenter);
        dialogLayout->addWidget(lblLegend);

        QScrollArea *mapScroll = new QScrollArea(mapDialog);
        mapScroll->setWidgetResizable(true);
        mapScroll->setFrameShape(QFrame::NoFrame);
        
        QWidget *gridContent = new QWidget();
        gridContent->setStyleSheet("background-color: #F8FAFC;");
        QGridLayout *gridLayout = new QGridLayout(gridContent);
        gridLayout->setSpacing(10);

        for (int i = 0; i < 100; ++i) {
            QPushButton *btnNum = new QPushButton(QString::number(i + 1), gridContent);
            btnNum->setFixedSize(42, 42);
            btnNum->setCursor(Qt::PointingHandCursor);

            const bool isAnswered = masterAnswersRegistry[i] != -4;
            if (isAnswered) {
                btnNum->setStyleSheet("background-color: #10B981; color: white; font-weight: bold; border-radius: 8px; font-family: 'Segoe UI'; border: none; font-size: 14px;");
            } else {
                btnNum->setStyleSheet("background-color: #FFFFFF; color: #64748B; border: 1px solid #E2E8F0; font-weight: 600; border-radius: 8px; font-family: 'Segoe UI'; font-size: 14px;");
            }

            gridLayout->addWidget(btnNum, i / 5, i % 5);

            connect(btnNum, &QPushButton::clicked, mapDialog, [this, mapDialog, i]() {
                currentPageIndex = i / questionsPerPage; 
                displayPage();                            
                mapDialog->accept();                      
            });
        }

        mapScroll->setWidget(gridContent);
        dialogLayout->addWidget(mapScroll);

        QPushButton *btnClose = new QPushButton("Yopish", mapDialog);
        btnClose->setFixedSize(140, 40);
        btnClose->setStyleSheet("background-color: #64748B; color: white; border-radius: 20px; font-weight: bold; font-family: 'Segoe UI';");
        dialogLayout->addWidget(btnClose, 0, Qt::AlignCenter);
        connect(btnClose, &QPushButton::clicked, mapDialog, &QDialog::accept);

        mapDialog->exec(); 
    }
    void revealPersonalityResult(const QString &type) {
        if (stackedWidget->count() <= 4) { createResultsScreen(); }
        updateResultsContent(type);
        stackedWidget->setCurrentIndex(4); 
    }

    void createResultsScreen() {
        QWidget *resultsWidget = new QWidget();
        resultsWidget->setStyleSheet("background-color: #F8FAFC;");
        QVBoxLayout *mainLayout = new QVBoxLayout(resultsWidget);
        mainLayout->setContentsMargins(50, 40, 50, 40);
        mainLayout->setSpacing(25);

        QLabel *lblTitle = new QLabel("✨ Sizning Shaxsiyat Natijangiz ✨", this);
        lblTitle->setStyleSheet("font-size: 28px; font-weight: 800; color: #1E293B; font-family: 'Segoe UI';");
        lblTitle->setAlignment(Qt::AlignCenter);
        mainLayout->addWidget(lblTitle);

        QLabel *lblShareHint = new QLabel(
            "Natijangizni do‘stlaringiz bilan tushunarli izoh va tavsif bilan ulashing.",
            this);
        lblShareHint->setAlignment(Qt::AlignCenter);
        lblShareHint->setWordWrap(true);
        lblShareHint->setStyleSheet("font-size: 15px; color: #64748B; font-family: 'Segoe UI';");
        mainLayout->addWidget(lblShareHint);

        QWidget *cardWidget = new QWidget(this);
        cardWidget->setStyleSheet("background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 16px;");
        QVBoxLayout *cardLayout = new QVBoxLayout(cardWidget);
        cardLayout->setContentsMargins(35, 30, 35, 30);
        cardLayout->setSpacing(15);

        lblResultType = new QLabel("TYPE", this);
        lblResultType->setStyleSheet("font-size: 42px; font-weight: 800; color: #3B82F6; font-family: 'Segoe UI';");
        lblResultType->setAlignment(Qt::AlignCenter);
        cardLayout->addWidget(lblResultType);

        lblResultDesc = new QLabel(this);
        lblResultDesc->setWordWrap(true);
        lblResultDesc->setStyleSheet("font-size: 16px; color: #334155; line-height: 28px; font-family: 'Segoe UI';");
        cardLayout->addWidget(lblResultDesc);

        mainLayout->addWidget(cardWidget);
        mainLayout->addStretch();

        QHBoxLayout *btnLayout = new QHBoxLayout();
        btnLayout->setSpacing(15);

        QPushButton *btnShare = new QPushButton("🔗 Natijani ulashish", this);
        btnShare->setFixedHeight(50);
        btnShare->setCursor(Qt::PointingHandCursor);
        btnShare->setStyleSheet("background-color: #10B981; color: white; font-size: 15px; font-weight: bold; border-radius: 25px; font-family: 'Segoe UI'; padding: 0 20px;");
        
        QPushButton *btnAllTypes = new QPushButton("📚 Barcha tiplar haqida", this);
        btnAllTypes->setFixedHeight(50);
        btnAllTypes->setCursor(Qt::PointingHandCursor);
        btnAllTypes->setStyleSheet("background-color: #FFFFFF; color: #475569; border: 2px solid #E2E8F0; font-size: 15px; font-weight: 600; border-radius: 25px; font-family: 'Segoe UI'; padding: 0 20px;");

        QPushButton *btnHome = new QPushButton("🏠 Bosh menyu", this);
        btnHome->setFixedHeight(50);
        btnHome->setCursor(Qt::PointingHandCursor);
        btnHome->setStyleSheet("background-color: #3B82F6; color: white; font-size: 15px; font-weight: bold; border-radius: 25px; font-family: 'Segoe UI'; padding: 0 20px;");

        btnLayout->addWidget(btnShare);
        btnLayout->addWidget(btnAllTypes);
        btnLayout->addWidget(btnHome);
        mainLayout->addLayout(btnLayout);

        connect(btnShare, &QPushButton::clicked, this, [this]() {
            const QString type = lblResultType->text();
            const QMap<QChar, QString> traitDescriptions = {
                {'E', "Ekstravert — energiyani muloqot va tashqi faollikdan olishi mumkin"},
                {'I', "Introvert — tinch muhit va mustaqil mulohazani afzal ko‘rishi mumkin"},
                {'S', "Realistik — aniq faktlar va amaliy tafsilotlarga tayanishi mumkin"},
                {'N', "Intuitiv — g‘oyalar, bog‘liqliklar va kelajak imkoniyatlariga e'tibor berishi mumkin"},
                {'T', "Mantiqiy — qarorlarni tahlil va izchillik asosida ko‘rishi mumkin"},
                {'F', "His-tuyg‘uga e'tiborli — qarorlarda qadriyatlar va odamlarga ta'sirni hisobga olishi mumkin"},
                {'J', "Rejali — tartib va oldindan belgilangan rejalardan qulaylik topishi mumkin"},
                {'P', "Moslashuvchan — ochiq imkoniyatlar va vaziyatga qarab ish tutishni yoqtirishi mumkin"}
            };
            const QStringList dimensions = {
                traitDescriptions.value(type[0]),
                traitDescriptions.value(type[1]),
                traitDescriptions.value(type[2]),
                traitDescriptions.value(type[3])
            };

            QTextDocument descriptionDocument;
            descriptionDocument.setHtml(lblResultDesc->text());

            const QString shareText = QString(
                "✨ MENING SHAXSIYAT TESTIM NATIJASI ✨\n\n"
                "Mening tipim: %1\n\n"
                "Bu harflar nimani anglatadi:\n• %2\n• %3\n• %4\n• %5\n\n"
                "Qisqacha tavsif:\n%6\n\n"
                "Bu test o‘zini anglash uchun; natija shaxsiyatni qat'iy belgilamaydi.\n\n"
                "Sizning tipingiz qanday? Shaxsiyat testini sinab ko‘ring!")
                .arg(type, dimensions[0], dimensions[1], dimensions[2], dimensions[3],
                     descriptionDocument.toPlainText().trimmed());

            QApplication::clipboard()->setText(shareText);
            QMessageBox::information(
                this,
                "Ulashishga tayyor",
                "To‘liq natija va harflar izohi nusxalandi. Uni Telegram, WhatsApp yoki boshqa chatga joylashtirib do‘stlaringizga yuboring.");
        });

        connect(btnAllTypes, &QPushButton::clicked, this, [this]() { stackedWidget->setCurrentIndex(3); });

        connect(btnHome, &QPushButton::clicked, this, [this]() {
            currentPageIndex = 0;
            masterAnswersRegistry.fill(-4, 100);
            stackedWidget->setCurrentIndex(0); 
        });

        stackedWidget->addWidget(resultsWidget);
    }

    void updateResultsContent(const QString &type) {
        lblResultType->setText(type);
        QString desc = "";
        if (type == "INTJ") {
            desc = "<b>Siz — Strategsiz!</b> Dunyoqarashingiz nihoyatda keng, chuqur intellekt va mukammal tahliliy zakovat sohibisiz. "
                   "Siz shunchaki xayol surmaysiz, har bir maqsadga erishishning mukammal strategiyasini tuza olasiz. "
                   "Mustaqil fikrlashingiz va qat'iyatingiz sizni har qanday jamoada eng noyob va qadrli shaxsga aylantiradi. "
                   "O'z kuchingizga ishoning, siz dunyoni o'zgartira oladigan buyuk g'oyalar ijodkorisiz! 🌟";
        } else if (type == "INFP") {
            desc = "<b>Siz — Mediatorsiz!</b> Qalbi toza, atrofga faqat yaxshilik ulashuvchi va yuksak idealist insonsiz. "
                   "Odamlarning his-tuyg'ularini tushunish va ularga chin dildan hamdard bo'lish qobiliyatingiz sizga berilgan buyuk tuhfadir. "
                   "Siz bor joyda samimiyat va go'zallik gullab-yashnaydi. O'z qadriyatlaringizga sodiqligingiz va ijodiy dunyongiz "
                   "bilan atrofdagilarni ilhomlantirishda davom eting. Siz dunyoga juda keraksiz! ❤️";
        } else if (type == "ENFP") {
            desc = "<b>Siz — Ilhomlantiruvchisiz!</b> Energiyangiz tugamas buloq, har qanday davraga yorug'lik va quvonch olib kira olasiz. "
                   "Kreativ fikrlashingiz va odamlar bilan tez til topishishingiz sizni ajoyib yetakchiga aylantiradi. "
                   "Siz cheklovlarni yoqtirmaysiz, har doim yangilikka intilasiz va hayotning go'zal tomonlarini ko'ra olasiz. "
                   "Sizning tabassumingiz va kuchli shijoatingiz atrofingizdagilarga motivatsiya beradi. O'zligingiz bilan g'ururlaning! 🚀";
        } else if (type == "ISTJ") {
            desc = "<b>Siz — Himoyachisiz!</b> Mas'uliyat, sadoqat va ishonchlilik timsolisiz. Agar siz biror ishga va'da bergan bo'lsangiz, "
                   "unga 100% erishishni burchingiz deb bilasiz. Tizimli ish tutishingiz va faktlarga bo'lgan hurmatingiz sababli, "
                   "har qanday murakkab vaziyatda ham tartib o'rnata olasiz. Yaqinlaringiz va jamiyat siz kabi mustahkam tayanchni yuksak qadrlaydi. "
                   "Siz bor joyda har doim xavfsizlik va barqarorlik ta'minlanadi! 💎";
        } else {
            desc = QString("<b>Siz — %1 tipidagi betakror shaxssiz!</b> Murakkab va ajoyib xislatlar uyg'unligiga egasiz. "
                           "Fikrlash tarzingiz, hayotiy moyilliklaringiz sizni boshqalardan ajratib turuvchi o'ziga xos muvozanatni hosil qilgan. "
                           "O'z yo'lingizdan dadil ketishda davom eting, siz har qanday sohada yuksak cho'qqilarni zabt etishga qodirsiz! 🎯").arg(type);
        }
        lblResultDesc->setText(desc);
    }

    void createGuideScreen() {
        QWidget *guideWidget = new QWidget();
        guideWidget->setStyleSheet("background-color: #F8FAFC;");
        QVBoxLayout *layout = new QVBoxLayout(guideWidget);
        layout->setContentsMargins(32, 24, 32, 24);
        layout->setSpacing(18);

        struct TypeProfile {
            QString code;
            QString category;
            QString title;
            QString quote;
            QString body;
            QString strength;
            QString advice;
        };

        const QVector<TypeProfile> profiles = {
            {
                "INTJ",
                "🧠 ANALITIKLAR — Fikrlash kuchi",
                "Me’mor 🏛️",
                "“Boshqalar devorni ko‘radi. Siz esa uning ortida qanday dunyo yashiringanini tasavvur qilasiz.”",
                "Siz uchun hayot shunchaki yashab o‘tiladigan yo‘l emas — u tushunilishi, tahlil qilinishi va yaxshilanishi mumkin bo‘lgan murakkab bir tizim. Siz har bir narsaning sababini bilishni, voqealar ortidagi qonuniyatlarni topishni va kelajakni oldindan tasavvur qilishni yoqtirasiz. Ko‘pchilik bugungi kun bilan band bo‘lganida, siz ertangi kun haqica o‘ylayotgan bo‘lishingiz mumkin.\n\nSizning eng katta qudratingiz — mustaqil fikrlashingiz. Sizga hamma ergashayotgan yo‘l to‘g‘ri bo‘lishi shart emas. Agar o‘z xulosangizga ishonsangiz, yolg‘iz bo‘lsangiz ham o‘z yo‘lingizdan borishingiz mumkin. Siz his-tuyg‘ularingizni har doim ham ochiq ko‘rsatmasligingiz mumkin, ammo bu sizda hislar yo‘q degani emas. Shunchaki, siz uchun ishonch balandparvoz so‘zlardan ko‘ra amallarda namoyon bo‘ladi.",
                "strategik fikrlash, mustaqillik va uzoqni ko‘ra bilish.",
                "har bir muammoni hal qilish shart emas, ba'zida hayotning o‘zidan zavqlanish ham muhim."
            },
            {
                "INTP",
                "🧠 ANALITIKLAR — Fikrlash kuchi",
                "Mantiqshunos 🔬",
                "“Sizni javoblar emas, javoblarga olib boradigan savollar hayratga soladi.”",
                "Sizning miyangiz oddiygina ishlamaydi — u tinimsiz savollar beradi. Nega bunday? Boshqacha bo‘lishi mumkinmi? Hamma ishongan narsa haqiqatan ham to‘g‘rimi? Siz uchun dunyo tugallangan haqiqatlar to‘plami emas, balki kashf qilinishi kerak bo‘lgan ulkan jumboqdir.\n\nSiz boshqalar sezmaydigan bog‘liqliklarni ko‘rishingiz, murakkab g‘oyalarni tahlil qilishingiz va noodatiy yechimlarni topishingiz mumkin. Sizni qiziqtirgan mavzu topildimi, soatlarning qanday o‘tganini ham sezmay qolishingiz ehtimol. Ba'zida xayollaringiz shu qadar chuqur bo‘ladiki, oddiy kundalik ishlar sizga zerikarli tuyuladi.\n\nSizning fikrlashingiz boshqalarnikidan farq qilishi kamchilik emas. Aynan o‘sha noodatiy qarashlar yangi g‘oyalarga yo‘l ochishi mumkin.",
                "tahlil, qiziquvchanlik va intellektual ijodkorlik.",
                "ajoyib g‘oya amaliyotga aylangandagina o‘z imkoniyatini to‘liq namoyon qiladi."
            },
            {
                "ENTJ",
                "🧠 ANALITIKLAR — Fikrlash kuchi",
                "Qo‘mondon 👑",
                "“Muammo paydo bo‘lganda, siz aybdorni emas, yechimni izlaysiz.”",
                "Siz uchun katta maqsadlar qo‘rqinchli emas — ular harakat boshlash uchun sababdir. Siz vaziyatni tez baholashni, ustuvor vazifalarni belgilashni va odamlarni umumiy maqsad sari birlashtirishni yoqtirishingiz mumkin. Boshqalar hali reja haqida gaplashayotganida, siz allaqachon birinchi qadamni tashlashni o‘ylayotgan bo‘lasiz.\n\nSizda tashabbus ko‘rsatish va mas'uliyatni zimmasiga olishga moyillik bor. Qiyin qarorlar oldida chekinmasligingiz, tartibsizlikdan tizim yaratishga intilishingiz sizni tabiiy tashkilotchiga aylantirishi mumkin. Siz uchun muvaffaqiyat shunchaki orzu emas — unga erishish uchun quriladigan yo‘ldir.\n\nLekin haqiqiy kuch faqat boshqarishda emas. Ba'zida boshqalarning fikrini tinglash, yordam so‘rash va sekinroq harakat qilish ham yetuklik belgisidir.",
                "yetakchilik, qat'iyat va strategik tashkilotchilik.",
                "odamlar sizning rejangizni emas, o‘zlarini ham shu rejaning muhim qismi deb his qilishni xohlashadi."
            },
            {
                "ENTP",
                "🧠 ANALITIKLAR — Fikrlash kuchi",
                "Bahslashuvchi ⚡",
                "“Siz uchun ‘bunday qibly bo‘lmaydi’ degan gap — yangi savolning boshlanishi.”",
                "Sizning tasavvuringiz odatiy chegaralarga sig‘ishni yoqtirmaydi. Siz g‘oyalarni sinashni, noodatiy fikrlarni muhokama qilishni va hammaga ayon bo‘lib tuyulgan narsalarga boshqa tomondan qarashni yaxshi ko‘rishingiz mumkin. Sizningcha, biror fikrni tekshirish uchun uni savol ostiga qo‘yishdan qo‘rqmaslik kerak.\n\nSuhbat siz uchun shunchaki gaplashish emas — yangi imkoniyatlarni kashf qilish maydoni. Siz tez fikrlashingiz, vaziyatga moslashishingiz va kutilmagan yechimlar topishingiz mumkin. Sizni ayniqsa erkin fikrlash, yangilik va intellektual chaqiriqlar ruhlantiradi.\n\nSizning g‘oyalaringiz ba'zan boshqalarga juda jasur yoki g‘alati ko‘rinishi mumkin. Ammo har bir yangilik avval kimningdir xayolida paydo bo‘ladi.",
                "topqirlik, moslashuvchanlik va g‘oyalar yaratish.",
                "eng kuchli g‘oya — nafaqat qiziqarli, balki oxirigacha amalga oshirilgan g‘oya hamdir."
            },
            {
                "INFJ",
                "💙 DIPLOMATLAR — Ma'no va insoniylik",
                "Himoyachi 🔮",
                "“Siz ba'zan insonning aytgan gapidan ko‘ra, aytolmagan gapini yaxshiroq his qilasiz.”",
                "Siz uchun insonlarni tushunish oddiy suhbatdan chuqurroq jarayon bo‘lishi mumkin. Siz so‘zlar ortidagi ma'noga, odamlarning ichki kechinmalariga va hayotdagi katta savollarga e'tibor berasiz. Ko‘pchilik sezmay o'tib ketadigan mayda o‘zgarishlar sizning e'tiboringizni tortishi mumkin.\n\nSiz shunchaki yaxshi inson bo‘lishni emas, atrofingizda qandaydir ijobiy iz qoldirishni xohlashingiz mumkin. Siz uchun muvaffaqiyatning qiymati faqat erishilgan natijada emas, balki bu natija kimningdir hayotini qanday o‘zgartirganida hamdir.\n\nBa'zida boshqalarni chuqur tushunishga urinib, o‘z ehtiyojlaringizni unutishingiz mumkin. Ammo sizning ham dam olishga, tushunilishga va yordam olishga haqqingiz bor.",
                "hamdardlik, teran kuzatuvchanlik va maqsadga sodiqlik.",
                "dunyoni yaxshilash uchun o‘zingizni qurbon qilishingiz shart emas."
            },
            {
                "INFP",
                "💙 DIPLOMATLAR — Ma'no va insoniylik",
                "Vositachi 🌱",
                "“Dunyo sizdan boshqalarga o‘xshashingizni kutishi mumkin. Siz esa o‘zingizga xiyonat qilmaslikni xohlaysiz.”",
                "Siz uchun ichki qadriyatlar juda muhim. Siz nima to‘g‘ri, nima samimiy va nima chinakam ahamiyatga ega ekanini tushunishga intilishingiz mumkin. Boshqalar uchun oddiy ko‘ringan voqea sizda chuqur hislar yoki uzoq davom etadigan fikrlarni uyg‘otishi ehtimol.\n\nSizning tasavvuringiz boy, ichki dunyongiz esa boshqalarga har doim ham to‘liq ko‘rinmasligi mumkin. Siz hikoyalar, musiqa, san'at, g‘oyalar yoki insonlarning hayotiy tajribalari orqali o‘zingizni ifoda etishingiz mumkin. Siz uchun samimiylik soxta mukammallikdan qadrliroq.\n\nSiz sezgir bo‘lishingiz mumkin, ammo sezgirlik zaiflik bilan bir xil emas. Hislaringizni tushunishni o‘rgansangiz, uklar qarorlaringizga chuqurlik va insoniylik qo‘shishi mumkin.",
                "ijodkorlik, samimiylik va kuchli qadriyatlar.",
                "o‘z qadriyatlaringizni himoya qilish bilan birga, o‘z manfaatlaringizni ham himoya qilishni unutmang."
            },
            {
                "ENFJ",
                "💙 DIPLOMATLAR — Ma'no va insoniylik",
                "Bosh qahramon 🌟",
                "“Siz odamlarning faqat bugun kim ekanini emas, ertaga kim bo‘lishi mumkinligini ham ko‘ra olasiz.”",
                "Siz uchun insonning imkoniyatlari uning hozirgi holatidan kattaroq bo‘lishi mumkin. Siz boshqalarni qo‘llab-quvvatlashni, jamoani birlashtirishni va odamlarning o‘ziga bo‘lgan ishonchini oshirishni yoqtirishingiz mumkin. Atrofingizdagi insonlar sizning e'tiboringiz va dalda berishingizdan kuch olishlari ehtimol.\n\nSizning yetakchiligingiz faqat buyruq berishda emas, boshqalarga o‘z qobiliyatlarini namoyon qilish uchun imkon yaratishda ko‘rinishi mumkin. Siz uchun birgalikdagi muvaffaqiyatning o‘ziga xos qadri bor.\n\nBu doimo boshqalarga kuch beradigan insonning o‘zi ham ba'zida charchaydi. Siz ham hammani xursand qilishga majbur emassiz. Sizning qadringiz boshqalarga qanchalik ko‘p yordam berganingiz bilan o‘lchanmaydi.",
                "ilhomlantirish, muloqot va odamlarni birlashtirish.",
                "boshqalarga yo‘l ko‘rsatish bilan birga, o‘z yo‘lingizni ham tanlang."
            },
            {
                "ENFP",
                "💙 DIPLOMATLAR — Ma'no va insoniylik",
                "Kampaniyachi 🎨",
                "“Siz uchun har bir yangi kun — hali kashf qilinmagan imkoniyatlar bilan to‘la sahifa.”",
                "Siz hayotdagi imkoniyatlarni tez ilg‘ashingiz, yangi odamlar va g‘oyalardan ilhom olishingiz mumkin. Sizni yangilik, erkinlik va samimiy aloqalar ruhlantiradi. Biror fikr sizni hayajonga solsa, boshqalarga ham uning naqadar qiziqarli ekanini ko‘rsatishni xohlashingiz mumkin.\n\nSizning ijodkorligingiz faqat san'at bilan cheklanmaydi. Siz noodatiy yechimlar, yangi loyihalar yoki odamlarni birlashtiradigan tashabbuslar orqali ham o‘zingizni namoyon qilishingiz mumkin. Siz dunyoga faqat qanday bo‘lsa, shunday qarash bilan cheklanmay, qanday bo‘lishi mumkinligini ham tasavvur qilasiz.\n\nSizda ko‘plab qiziqishlar bo‘lishi mumkin. Bu boylik, ammo ba'zida diqqatni bir joyga jamlash qiyinlashadi. Bitta orzuni oxirigacha olib borish sizga yangi eshiklarni ochishi mumkin.",
                "ijodkorlik, g‘ayrat va insonlar bilan aloqa o‘rnatish.",
                "sizning imkoniyatlaringiz ko‘p, lekin ulardan birini tanlab, unga vaqt berish ham katta jasoratdir."
            },
            {
                "ISTJ",
                "💚 QO‘RIQCHILAR — Ishonch va barqarorlik",
                "Logistik 📋",
                "“Boshqalar va'da beradi. Siz esa va'daning bajarilishiga harakat qilasiz.”",
                "Siz uchun ishonch shunchaki chiroyli so‘z emas. U mas'uliyat, tartib va amallarda namoyon bo‘ladi. Siz vazifalarni puxta bajarishni, aniq qoidalarga amal qilishni va ishni yarim yo‘lda tashlab ketmaslikni qadrlashingiz mumkin.\n\nSizning kuchingiz ko‘pincha baland ovozda namoyon bo‘lmaydi. U o‘z vaqtida bajarilgan vazifalarda, e'tibordan chetda qolmagan tafsilotlarda va qiyin paytda ham o‘z so‘zida turishda ko‘rinadi. Odamlar sizga ishonishlari mumkin, chunki siz mas'uliyatni jiddiy qabul qilasiz.\n\nBa'zida tanish usul eng xavfsiz yo‘l bo‘lib ko‘rinishi mumkin. Lekin yangi tajribalarni sinab ko‘rish ham sizning puxtaligingizga zid emas.",
                "ishonchlilik, tartib va qat'iyat.",
                "eng yaxshi tizim ham vaqti-vaqti bilan yangilanishga muhtoj."
            },
            {
                "ISFJ",
                "💚 QO‘RIQCHILAR — Ishonch va barqarorlik",
                "Himoyachi 🛡️",
                "“Sizning mehringiz ba'zan hech kim sezmaydigan, ammo hamma his qiladigan narsadir.”",
                "Siz atrofingizdagi insonlarning ehtiyojlarini sezishingiz, mayda tafsilotlarni eslab qolishingiz va boshqalarga qulaylik yaratishga intilishingiz mumkin. Siz uchun mehr har doim katta so‘zlar bilan ifodalanmaydi. Ba'zida u vaqtida berilgan yordamda, eslab qolingan kichik narsada yoki qiyin paytda yoningizda qolishda namoyon bo‘ladi.\n\nSiz sadoqat va ishonchni qadrlaysiz. Yaqinlaringizga g‘amxo‘rlik qilish sizga ma'no berishi mumkin. Sizning hissangiz har doim ko‘zga tashlanmasligi ehtimol, ammo bu uning ahamiyatini kamaytirmaydi.\n\nFaqat bir narsani unutmang: boshqalarning ehtiyojlarini sezish qobiliyatingiz sizni doimo hamma uchun mavjud bo‘lishga majbur qilmaydi. Sizning hislaringiz va vaqtingiz ham qadrli.",
                "mehribonlik, sadoqat va tafsilotlarga e'tibor.",
                "o‘zingizga ko‘rsatgan g‘amxo‘rligingiz ham boshqalarga ko‘rsatganingiz kabi muhim."
            },
            {
                "ESTJ",
                "💚 QO‘RIQCHILAR — Ishonch va barqarorlik",
                "Boshqaruvchi 🏗️",
                "“Tartibsizlik ichida imkoniyatni ko‘rishingiz mumkin: to‘g‘ri reja bilan ko‘p narsani o‘zgartirish mumkin.”",
                "Siz uchun natija muhim. Siz vazifalarni tartibga solishni, mas'uliyatlarni taqsimlashni va aniq maqsad sari harakat qilishni yoqtirishingiz mumkin. Biror ish bajarilishi kerak bo‘lsa, siz uning qanday amalga oshirilishini o‘ylashga moyilsiz.\n\nSiz jamoaga tuzilma va barqarorlik olib kirishingiz mumkin. Qoidalarning aniq bo‘lishi, har kim o‘z vazifasini tushunishi va mehnatning natija berishi siz uchun muhim. Sizning qat'iyligingiz murakkab vaziyatlarda boshqalarga tayanch bo‘lishi mumkin.\n\nAmmo hamma ham bir xil tezlikda ishlamaydi va har bir muammoning yagona yechimi bo‘lmasligi mumkin. Ba'zida boshqalarning usulini tinglash kutilmagan darajada yaxshi natija beradi.",
                "tashkilotchilik, mas'uliyat va amaliy qarorlar.",
                "kuchli rahbar nafaqat ishni boshqaradi, balki odamlarning o‘sishiga ham imkon beradi."
            },
            {
                "ESFJ",
                "💚 QO‘RIQCHILAR — Ishonch va barqarorlik",
                "Konsul 🤝",
                "“Siz odamlar o‘zlarini begona emas, kerakli va qadrlangan his qiladigan muhit yaratishingiz mumkin.”",
                "Siz uchun insonlar o‘rtasidagi munosabatlar katta ahamiyatga ega. Siz boshqalarning kayfiyati va his-tuyg'ulariga e'tibor berishingiz, odamlarni birlashtirishni va atrofingizda samimiy muhit yaratishni yoqtirishingiz mumkin. Ko‘pchilik chetda qolib ketadigan vaziyatlarda siz ularni suhbatga qo‘shishga harakat qilishingiz ehtimol.\n\nSizning ijtimoiy qobiliyatingiz faqat suhbatlashishda emas. Siz odamlar o‘rtasida ishonchni mustahkamlash, kelishmovchiliklarni yumshatish va jamoaning birligini saqlashga hissa qo‘shishingiz mumkin.\n\nSiz boshqalarning fikrini qadrlashingiz tabiiy, lekin hammaning roziligini olish shart emas. Ba'zida o‘z fikringizni himoya qilish ham samimiylikning bir qismidir.",
                "hamkorlik, g‘amxo‘rlik va ijtimoiy sezgirlik.",
                "sizning qadringiz boshqalarning siz haqingizdagi fikridan kattaroq."
            },
            {
                "ISTP",
                "🧡 IZLOVCHILAR — Erkinlik va tajriba",
                "Usta 🔧",
                "“Boshqalar muammoni muhokama qiladi. Siz esa uni qanday tuzatish mumkinligini o‘ylaysiz.”",
                "Siz narsalarning qanday ishlashini tushunishga va muammolarni amalda hal qilishga qiziqishingiz mumkin. Siz uchun uzoq tushuntirishlardan ko‘ra, narsani sinab ko‘rish va natijani ko‘rish qiziqarliroq bo‘lishi mumkin.\n\nSiz vaziyatni kuzatish, muhim tafsilotlarni ajratish va zarur paytda tez qaror qabul qilishga moyil bo‘lishingiz mumkin. Texnologiya, mexanika, strategik o‘yinlar yoki amaliy ko‘nikmalar sizni o‘ziga tortishi ehtimol. Siz ko‘pingcha mustaqil ishlash va o‘z usulingizni topish imkoniyatini qadrlaysiz.\n\nHislaringizni har doim ham so‘z bilan ifodalamasligingiz mumkin. Ammo ba'zan yordam berish, muammoni hal qilish yoki yonida bo‘lish orqali ham e'tiboringizni ko‘rsatasiz.",
                "amaliy fikrlash, moslashuvchanlik va muammolarni hal qilish.",
                "hamma muammoni o‘zingiz hal qilishingiz shart emas. Ba'zida ochiq suhbat ham eng yaxshi yechimdir."
            },
            {
                "ISFP",
                "🧡 IZLOVCHILAR — Erkinlik va tajriba",
                "Sarguzashtchi 🎭",
                "“Siz dunyoni shunchaki ko‘rmay, uni o‘z uslubingizda his qilishni xohlaysiz.”",
                "Siz uchun go‘zallik, erkinlik va samimiylik muhim bo‘lishi mumkin. Siz boshqalarning tayyor qoliplariga moslashishdan ko‘ra, o‘zingizga mos yo‘lni topishni xohlashingiz mumkin. Siz ranglar, tovushlar, hislar yoki kundalik hayotdagi mayda lahzalardan boshqalar e'tibor bermaydigan ma'no topishingiz ehtimol.\n\nSizning ijodkorligingiz har doim sahnada yoki san'at asarida kuymaydi. U kiyinish uslubingizda, muammoga yondashuvingizda, odamlarga munosabatingizda yoki hayotni qanday kuzatishingizda namoyon bo‘lishi mumkin.\n\nSiz tinchlikni qadrlashingiz mumkin, lekin bu sizning qat'iy fikringiz yo‘q degani emas. Siz uchun muhim bo‘lgan narsalar haqida gapirishni o‘rgansangiz, ichki dunyongiz boshqalarga ham yaxshiroq ochiladi.",
                "estetik sezgi, samimiylik va moslashuvchanlik.",
                "o‘zligingizni saqlash bilan birga, katta orzular sari qat'iy qadam tashlashingiz ham mumkin."
            },
            {
                "ESTP",
                "🧡 IZLOVCHILAR — Erkinlik va tajriba",
                "Tadbirkor ⚡",
                "“Siz hayot chetdan tomosha qilish uchun emas, uning ichida harakat qilish uchun ekanini his qilishingiz mumkin.”",
                "Siz harakat, tajriba va real imkoniyatlarni qadrlashingiz mumkin. Yangi vaziyatlarga tez moslashish, odamlar bilan tez til topishish va kerakli paytda dadil qaror qabul qilish sizning kuchli tomonlaringizdan bo‘lishi mumkin.\n\nSiz uchun eng yaxshi dars ba'zida amaliy tajribaning o‘zi bo‘ladi. Siz sinab ko‘rishdan, raqobatdan va muammolarni bevosita hal qilishdan energiya olishingiz mumkin. Kutilmagan vaziyatlarda boshqalar ikkilanayotganida, siz vaziyatdan foydalanish yo‘lini topishingiz ehtimol.\n\nJasorat katta ustunlik, ammo eng yaxshi natijalar jasorat bilan hisob-kitob birlashganda yuzaga keladi. Kelajakni ham hisobga olish hozirgi imkoniyatlardan voz kechish degani emas.",
                "tezkorlik, dadillik va vaziyatga moslashish.",
                "ba'zi imkoniyatlar tez harakat qilishni, eng kattalari esa sabr bilan reja tuzishni talab qiladi."
            },
            {
                "ESFP",
                "🧡 IZLOVCHILAR — Erkinlik va tajriba",
                "Ko‘ngilochar 🌈",
                "“Siz oddiy bir lahzani ham esda qoladigan xotiraga aylantirishga hissa qo‘shishingiz mumkin.”",
                "Siz hayotning o‘zidan zavq olishni, odamlar bilan yaqin aloqa o‘rnatishni va atrofingizdagi muhitga jon bag‘ishlashni yoqtirishingiz mumkin. Siz boshqalarning kayfiyatini ko‘tarishingiz, yangi tajribalarga ochiq bo‘lishingiz va ayni damdagi imkoniyatlarni qadrlashingiz ehtimol.\n\nSizning quvnoqligingiz yuzaki ekanini anglatmaydi. Siz ham jiddiy hislar, katta orzular va chuqur munosabatlarga ega bo‘lishingiz mumkin. Sizning o‘ziga xosligingiz — hayotni faqat vazifalar ro‘yxati sifatida emas, balki his etiladigan tajriba sifatida ko‘rishingizda.\n\nBa'zida hozirgi zavq kelajakdagi rejalarni ortga surishi mumkin. O‘zingizga yoqadigan hayotni qurish uchun nafaqat go‘zal lahzalar, balki ularni uzoq muddat davom ettiradigan odatlar ham kerak.",
                "samimiylik, ijtimoiy faollik va hozirgi lahzadan zavqlanish.",
                "siz boshqalarning hayotiga quvonch olib kirishingiz mumkin, lekin o‘z orzularingizni amalga oshirish uchun ham vaqt ajrating."
            }
            // Part 2 profiles are complete; append additional profiles here if needed.
        };

        QLabel *heading = new QLabel("Shaxsiyat turlari", guideWidget);
        heading->setAlignment(Qt::AlignCenter);
        heading->setStyleSheet("font-size: 26px; font-weight: 800; color: #1E293B; font-family: 'Segoe UI';");
        layout->addWidget(heading);

        QScrollArea *profileScroll = new QScrollArea(guideWidget);
        profileScroll->setWidgetResizable(true);
        profileScroll->setFrameShape(QFrame::NoFrame);

        QWidget *profileContent = new QWidget(profileScroll);
        profileContent->setStyleSheet("background-color: #F8FAFC;");
        QVBoxLayout *profileLayout = new QVBoxLayout(profileContent);
        profileLayout->setContentsMargins(8, 8, 8, 8);
        profileLayout->setSpacing(18);

        for (const TypeProfile &profile : profiles) {
            QWidget *card = new QWidget(profileContent);
            card->setStyleSheet("background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 16px;");
            QVBoxLayout *cardLayout = new QVBoxLayout(card);
            cardLayout->setContentsMargins(24, 22, 24, 22);
            cardLayout->setSpacing(10);

            QLabel *category = new QLabel(profile.category, card);
            category->setStyleSheet("font-size: 13px; font-weight: 700; color: #64748B; border: none;");
            cardLayout->addWidget(category);

            QLabel *title = new QLabel(QString("%1 — %2").arg(profile.code, profile.title), card);
            title->setStyleSheet("font-size: 22px; font-weight: 800; color: #1E293B; border: none;");
            cardLayout->addWidget(title);

            QLabel *quote = new QLabel(profile.quote, card);
            quote->setWordWrap(true);
            quote->setStyleSheet("font-size: 16px; font-style: italic; color: #3B82F6; border: none;");
            cardLayout->addWidget(quote);

            QLabel *body = new QLabel(profile.body, card);
            body->setWordWrap(true);
            body->setStyleSheet("font-size: 15px; line-height: 24px; color: #334155; border: none;");
            cardLayout->addWidget(body);

            QLabel *strength = new QLabel(QString("Kuchli tomoni: %1").arg(profile.strength), card);
            strength->setWordWrap(true);
            strength->setStyleSheet("font-size: 14px; font-weight: 600; color: #059669; border: none;");
            cardLayout->addWidget(strength);

            QLabel *advice = new QLabel(QString("Maslahat: %1").arg(profile.advice), card);
            advice->setWordWrap(true);
            advice->setStyleSheet("font-size: 14px; color: #475569; border: none;");
            cardLayout->addWidget(advice);

            profileLayout->addWidget(card);
        }
        profileLayout->addStretch();
        profileScroll->setWidget(profileContent);
        layout->addWidget(profileScroll);

        QPushButton *btnBack = new QPushButton("Bosh menyuga qaytish", guideWidget);
        btnBack->setFixedSize(220, 45);
        btnBack->setCursor(Qt::PointingHandCursor);
        btnBack->setStyleSheet("background-color: #475569; color: white; border-radius: 22px; font-weight: bold; font-family: 'Segoe UI';");
        layout->addWidget(btnBack, 0, Qt::AlignCenter);

        connect(btnBack, &QPushButton::clicked, this, [this]() { stackedWidget->setCurrentIndex(0); });
        stackedWidget->addWidget(guideWidget);
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    MainWindow window;
    window.show();
    return app.exec();
}

#include "main.moc"
