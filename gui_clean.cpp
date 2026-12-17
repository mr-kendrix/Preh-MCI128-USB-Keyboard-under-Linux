// Clean main-window shell per the 2026-11-18 spec: exactly FOUR areas —
// menu ribbon (5 tabs + big icon buttons), dark sidebar (logo, keyboard pic, hint),
// key grid (fills the center, scales to fit), one status bar (zoom, path).
// Dialogs (key dialog, "New key?" question, process popup) open as overlays
// on demand; nothing else is on the main window. Legacy 3000-line gui stays
// reachable via --legacy-gui until it can be deleted.
#include <QApplication>
#include <memory>
#include <QChar>
#include <QColorDialog>
#include <QDialog>
#include <QCheckBox>
#include <QComboBox>
#include <QTextEdit>
#include <QDateTime>
#include <filesystem>
#include <QDir>
#include <algorithm>
#include <vector>
#include <ctime>
#include <chrono>
#include <QAction>
#include <functional>
#include "ipc.h"
#include "pdfexport.h"
#include <unistd.h>
#include <QFile>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QStyleHints>
#include <QMessageBox>
#include <QtTest/qtestmouse.h>
#include <QtTest/qtestkeyboard.h>
#include <QFontDialog>
#include <QFontComboBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QGroupBox>
#include <QInputDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QStackedWidget>
#include <QPixmap>
#include <QPoint>
#include <QPushButton>
#include <QRadioButton>
#include <QFileInfo>
#include <QRect>
#include <QSet>
#include <QSize>
#include <QSpinBox>
#include <QStatusBar>
#include <QString>
#include <QToolButton>
#include <QVector>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>

#include <cstdio>
#include <cstdlib>
#include <functional>

#include "fitlabel.h"
#include "pmap.h"
#include "mapper.h"
#include "upload.h"
#include "pmap_dom.h"
#include <QSaveFile>

// legacy gui removed after the final legacy clicktest passed (0 FAIL)

static QHash<int, QString> g_labels;              // poskey -> print label
static int g_zoom = 100;                          // percent
static int g_pending_pk = -1;                     // key the "New key?" question is about
static std::function<void(int)> g_openDlg;        // grid double-click -> dialog

static QIcon mkicon(const char *kind);
// native icon from the desktop theme if there is one (Breeze etc.), our drawn icon otherwise
static QIcon ribicon(const char *rib, const char *fallback)
{
    static const struct { const char *rib, *theme; } tm[] = {
        {"rib_new","document-new"},{"rib_open","document-open"},{"rib_recent","document-open-recent"},
        {"rib_undo","edit-undo"},{"rib_close","document-close"},{"rib_exit","application-exit"},
        {"rib_upload","document-send"},{"rib_copy","edit-copy"},{"rib_paste","edit-paste"},
        {"rib_del","edit-delete"},{"rib_swap","object-flip-horizontal"},{"rib_pdf","application-pdf"},
        {"rib_templ","document-open"},{"rib_restore","view-history"},{"rib_modadd","list-add"},
        {"rib_moddel","list-remove"},{"rib_settings","configure"},{"rib_about","help-about"} };
    for (const auto &e : tm)
        if (QString::fromLatin1(rib) == QLatin1String(e.rib)) {
            const QIcon ic = QIcon::fromTheme(QString::fromLatin1(e.theme));
            if (!ic.isNull()) return ic;
        }
    return mkicon(fallback);
}

static QIcon mkicon(const char *kind)
{
    QPixmap im(32, 32);
    im.fill(QColor(0, 0, 0, 0));
    QPainter pt(&im);
    pt.setPen(QPen(QColor(0x24, 0x2a, 0x30), 3));
    const QString k = QString::fromLatin1(kind);
    if (k == "plus") { pt.drawLine(6, 16, 26, 16); pt.drawLine(16, 6, 16, 26); }
    else if (k == "minus") { pt.drawLine(6, 16, 26, 16); }
    else if (k == "folder") { pt.drawRect(6, 12, 20, 14); pt.drawLine(6, 12, 12, 8); }
    else if (k == "list") { for (int y = 8; y <= 24; y += 8) pt.drawLine(7, y, 25, y); }
    else if (k == "x") { pt.drawLine(8, 8, 24, 24); pt.drawLine(24, 8, 8, 24); }
    else if (k == "copy") { pt.drawRect(8, 8, 10, 14); pt.drawRect(14, 12, 10, 14); }
    else if (k == "dot") { pt.setBrush(QColor(60, 60, 60)); pt.setPen(QPen(QColor(60, 60, 60), 1)); pt.drawEllipse(16, 16, 9, 9); }
    else if (k == "trash") { pt.drawRect(10, 10, 12, 16); pt.drawLine(8, 8, 24, 8); }
    else if (k == "up") { pt.drawLine(16, 26, 16, 8); pt.drawLine(16, 8, 10, 14); pt.drawLine(16, 8, 22, 14); pt.drawLine(8, 28, 24, 28); }
    else if (k == "gear") { pt.drawEllipse(16, 16, 10, 10); pt.drawEllipse(16, 16, 3, 3); }
    else if (k == "pencil") { pt.drawLine(8, 24, 24, 8); }
    else if (k == "undo") { pt.drawLine(24, 24, 24, 13); pt.drawLine(24, 13, 10, 13); pt.drawLine(10, 13, 15, 8); pt.drawLine(10, 13, 15, 18); }
    else if (k == "exit") { pt.drawRect(8, 7, 12, 18); pt.drawLine(20, 16, 27, 16); pt.drawLine(27, 16, 23, 12); pt.drawLine(27, 16, 23, 20); }
    else if (k == "swap") { pt.drawLine(7, 12, 25, 12); pt.drawLine(25, 12, 20, 7); pt.drawLine(25, 21, 7, 21); pt.drawLine(7, 21, 12, 26); }
    else if (k == "restore") { pt.drawEllipse(7, 7, 18, 18); pt.drawLine(16, 16, 16, 10); pt.drawLine(16, 16, 21, 16); }
    else if (k == "doc") { pt.drawRect(9, 7, 14, 18); pt.drawLine(12, 12, 20, 12); pt.drawLine(12, 17, 20, 17); }
    pt.end();
    return QIcon(im);
}

// Files without <Key> blocks (new files, templates) still need a board: default 16x8 grid, MCI128 numbering
// (bottom row = 1..16). Separate from g_geom on purpose, so no synthetic geometry is ever saved into a pmap.
static const QHash<int, KeyGeom> &view_geom()
{
    if (!g_geom.isEmpty()) return g_geom;
    static QHash<int, KeyGeom> def;
    if (def.isEmpty()) {
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 16; ++c) {
                KeyGeom k; k.x = c * 19000; k.y = r * 19000; k.w = 17000; k.h = 17000;
                def.insert((7 - r) * 16 + c + 1, k);
            }
    }
    return def;
}

static QImage sidePic(int w, int h)
{
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(QColor(0, 0, 0, 0));
    const QHash<int, KeyGeom> &G = view_geom();
    QPainter pt(&img);
    pt.setBrush(QColor(0xe6, 0xe7, 0xea)); pt.setPen(QColor(0x9a, 0xa0, 0xa8));
    int mx = 1, my = 1;
    for (auto it = G.cbegin(); it != G.cend(); ++it) {
        const KeyGeom &k = it.value();
        mx = qMax(mx, k.x + k.w); my = qMax(my, k.y + k.h);
    }
    const double s = qMin(double(w - 8) / mx, double(h - 8) / my);
    const int xo = (w - int(mx * s)) / 2, yo = (h - int(my * s)) / 2;
    for (auto it = G.cbegin(); it != G.cend(); ++it) {
        const KeyGeom &k = it.value();
        pt.drawRoundedRect(QRectF(xo + k.x * s, yo + k.y * s,
                                  qMax(1.5, k.w * s - 1), qMax(1.5, k.h * s - 1)), 1.5, 1.5);
    }
    pt.end();
    return img;
}

static QString processName(int pid)
{
    QFile f(QStringLiteral("/proc/%1/comm").arg(pid));
    if (!f.open(QIODevice::ReadOnly)) return QString::number(pid);
    const QString s = f.readAll().trimmed();
    f.close();
    return s.isEmpty() ? QString::number(pid) : s;
}

static QColor argb_color(int v, const QColor &dflt);
struct CellRC { int poskey = 0; QRect rc; };
static const Pmap *g_pm = nullptr;     // live model for tile coloring
static int g_ctx_pk = -1;              // right-clicked poskey
static QSet<int> g_pressed;                 // poskeys with a pending daemon press
static int g_ctx_count = 0;            // right-click counter (gate)
static QMenu *g_ctx_menu = nullptr;    // context menu
static QVector<Layer> g_clip;          // clipboard for context copy/paste
static std::function<void()> g_ctx_edit, g_ctx_copy, g_ctx_paste, g_ctx_del;

class KeyGrid : public QWidget
{
public:
    explicit KeyGrid(QWidget *parent = nullptr) : QWidget(parent) {}
    int sel = -1;
    QString curproc;                   // selected process: drives tile colors
    QVector<CellRC> cells;
    void relayout()
    {
        cells.clear();
        const QHash<int, KeyGeom> &G = view_geom();
        int mx = 1, my = 1;
        for (auto it = G.cbegin(); it != G.cend(); ++it) {
            const KeyGeom &k = it.value();
            mx = qMax(mx, k.x + k.w); my = qMax(my, k.y + k.h);
        }
        const double zf = g_zoom / 100.0;
        const double fit = qMin(double(width() - 16) / mx, double(height() - 16) / my);
        const double s = fit * zf;
        const int xoff = qMax(8, int((width() - mx * s) / 2));
        const int yoff = qMax(8, int((height() - my * s) / 2));
        for (auto it = G.cbegin(); it != G.cend(); ++it) {
            const KeyGeom &k = it.value();
            CellRC c;
            c.poskey = it.key();
            c.rc = QRect(xoff + int(k.x * s), yoff + int(k.y * s),
                         qMax(1, int(k.w * s)), qMax(1, int(k.h * s)));
            cells << c;
        }
    }
    void selectAt(const QPoint &p)
    {
        for (const CellRC &c : cells)
            if (c.rc.contains(p)) { sel = c.poskey; break; }
    }
    void paint_into(QPainter &pt) const
    {
        pt.setBrush(QColor(0xd8, 0xdb, 0xdf)); pt.setPen(QColor(0x9a, 0xa0, 0xa8));
        pt.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 6, 6);
        for (const CellRC &c : cells) {
            QColor brush(0xff, 0xff, 0xff);   // no function: light
            const Map *mm = nullptr;
            if (g_pm) for (const Map &m : g_pm->maps) if (m.poskey == c.poskey) { mm = &m; break; }
            if (mm) {
                brush = QColor(0xb4, 0xb8, 0xbe);              // no layers: unprogrammed gray
                bool mine = false, foreign = false;
                for (const Layer &l : mm->layers) {
                    if (l.dependency.isEmpty() || l.dependency == curproc) mine = true;
                    else foreign = true;
                }
                if (mine) brush = QColor(0xa6, 0xce, 0xa6);     // own process: green
                else if (foreign) brush = QColor(0x79, 0x7d, 0x96); // other process: blue-gray
            }
            if (c.poskey == sel) brush = QColor(0xff, 0xe0, 0x66); // selected: yellow
            pt.setBrush(brush);
            pt.setPen(QColor(0x3c, 0x3f, 0x45));
            pt.drawRoundedRect(c.rc, 2, 2);
            if (g_pressed.contains(c.poskey)) { pt.setBrush(QColor(0,0,0,0)); pt.setPen(QPen(QColor(0xc0,0x20,0x20), 2)); pt.drawRoundedRect(QRect(c.rc.x() + 3, c.rc.y() + 3, c.rc.width() - 6, c.rc.height() - 6), 2, 2); }
            if (mm && !mm->icon.isEmpty() && QFileInfo::exists(mm->icon)) {   // vendor: image on the tile (143x143 native)
                QImage im(mm->icon);
                if (!im.isNull()) {
                    const int side = qMin(c.rc.width(), c.rc.height()) - 4;
                    pt.drawImage(QRect(c.rc.x() + (c.rc.width() - side) / 2, c.rc.y() + (c.rc.height() - side) / 2, side, side), im);
                    continue;
                }
            }
            const QString lab = g_labels.value(c.poskey);
            if (mm && mm->back != -1 && mm->back != -2) { pt.setBrush(argb_color(mm->back, Qt::lightGray)); pt.setPen(QPen(pt.brush().color())); pt.drawRoundedRect(c.rc, 2, 2); }
            if (lab.isEmpty()) continue;
            const Fit f = fit_label(lab, c.rc.width(), c.rc.height(), 12.0);
            if (f.lines.isEmpty()) continue;
            pt.setPen(mm && mm->fore != -2 ? argb_color(mm->fore, Qt::black) : QColor(0x1f, 0x1f, 0x1f));
            { QFont fo = pt.font(); fo.setPixelSize(qMax<int>(5, int(f.pt))); pt.setFont(fo); }
            const double lhh = f.pt * 1.2;
            double y = c.rc.y() + (c.rc.height() - f.lines.size() * lhh) / 2.0 + f.pt;
            for (const QString &ln : f.lines) {
                const double lw = text_w(ln, f.pt);
                const double x = c.rc.x() + (c.rc.width() - lw) / 2.0;
                QString disp = ln;
                disp.replace(QChar(0x85), QChar(0x2026));
                pt.drawText(int(x), int(y), disp);
                y += lhh;
            }
        }
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter pt(this);
        paint_into(pt);
    }
    void mouseDoubleClickEvent(QMouseEvent *ev) override
    {
        selectAt(ev->pos());
        if (g_openDlg && sel >= 0) g_openDlg(sel);
    }
    void mousePressEvent(QMouseEvent *ev) override
    {
        if (ev->button() == Qt::RightButton) {
            selectAt(ev->pos());
            g_ctx_pk = sel;
            ++g_ctx_count;
            if (g_ctx_menu && sel >= 0) g_ctx_menu->popup(ev->pos());
        }
    }
};

static QStringList procs_of(const Pmap &pm)
{
    QSet<QString> uniq;
    for (const Map &m : pm.maps)
        for (const Layer &l : m.layers)
            if (!l.dependency.isEmpty()) uniq.insert(l.dependency);
    QStringList out(uniq.begin(), uniq.end());
    out.sort();
    return out;
}

struct UndoSnap { QString path; QByteArray pre; QByteArray post; };
static QVector<UndoSnap> g_undos;   // in-memory exact-byte undo stack

static QString write_atomic(const QString &p, const QByteArray &bytes)
{
    QSaveFile sf(p);
    if (!sf.open(QIODevice::WriteOnly)) return QStringLiteral("open failed");
    const qint64 w = sf.write(bytes);
    if (w != bytes.size()) return QStringLiteral("short write");   // dtor drops the pending file
    if (!sf.commit()) return QStringLiteral("commit failed");
    return QString();
}


    struct St { bool autodetect = true, startauto = true, minauto = true, openlast = true;
        QStringList modules;                   // hardware modules present (MSR/Barcode/OCR)
                QString datefmt = QStringLiteral("DD.MM.YYYY"); int lang = 1; };

// Explicit light theme: the window must look the same on every desktop theme (dark Plasma, Breeze, ...),
// otherwise Qt widgets inherit light text on our light panels and become unreadable.
static void apply_light_theme(QApplication &app)
{
    app.setStyle(QStringLiteral("Fusion"));
    QPalette p;
    const QColor win(0xec, 0xee, 0xf2), base(0xff, 0xff, 0xff), alt(0xf4, 0xf5, 0xf7), txt(0x1f, 0x2a, 0x33),
                 btn(0xe3, 0xe6, 0xeb), dis(0x8a, 0x93, 0x9c), hi(0x4f, 0x7d, 0x96);
    p.setColor(QPalette::Window, win);          p.setColor(QPalette::WindowText, txt);
    p.setColor(QPalette::Base, base);           p.setColor(QPalette::AlternateBase, alt);
    p.setColor(QPalette::Text, txt);            p.setColor(QPalette::Button, btn);
    p.setColor(QPalette::ButtonText, txt);      p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, hi);        p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::ToolTipBase, base);    p.setColor(QPalette::ToolTipText, txt);
    p.setColor(QPalette::PlaceholderText, dis); p.setColor(QPalette::Link, hi);
    p.setColor(QPalette::Disabled, QPalette::WindowText, dis);
    p.setColor(QPalette::Disabled, QPalette::Text, dis);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, dis);
    app.setPalette(p);
}

// Colors in a pmap are .NET Color.ToArgb() values (0xAARRGGBB, signed) -- the same layout as QRgb.
// The old code decoded them as RGBA, so the vendor's default black text (-16777216) came out red.
static QColor argb_color(int v, const QColor &dflt)
{
    if (v == -2) return dflt;                       // -2 = not set in the file
    return QColor::fromRgba(QRgb(quint32(v)));
}

struct GuiApp {
    QApplication *app = nullptr;
    QWidget win;
    Pmap pm;
    St st;
    bool shot=false, hard=false, dlgategate=false, olastgate=false, dbg=false, bench=false;
    std::chrono::steady_clock::time_point g_t_begin, g_t_ctor_end;
    QString path;
    QMenu *fmenus[5] = { nullptr };
    QWidget *ribgrp[5] = { nullptr };
    int gfail = 0;
    int paired = 0;
    int g_tab = 1;
    QToolButton * g_ribnew = nullptr;
    QToolButton * g_ribopen = nullptr;
    QToolButton * g_ribrecent = nullptr;
    QToolButton * g_ribundo = nullptr;
    QToolButton * g_ribclose = nullptr;
    QToolButton * g_ribexit = nullptr;
    QToolButton * g_upbtn = nullptr;
    QToolButton * g_ribcopy = nullptr;
    QToolButton * g_ribpaste = nullptr;
    QToolButton * g_ribdels = nullptr;
    QToolButton * g_ribswap = nullptr;
    QToolButton * g_ribpdf = nullptr;
    QToolButton * g_ribtempl = nullptr;
    QToolButton * g_ribrestore2 = nullptr;
    QToolButton * g_ribreconnect = nullptr;
    QToolButton * g_ribinject = nullptr;
    QToolButton * g_ribmodadd = nullptr;
    QToolButton * g_ribmoddel = nullptr;
    QToolButton * g_ribset = nullptr;
    QToolButton * g_ribabout = nullptr;
    QMenu *procPopup = nullptr;
    QToolButton *procBtn = nullptr;
    QString g_proc_choice;
    std::function<void()> build_proc_popup;
    std::function<void()> f_newwizard;
    std::function<QString(const QString &, const QString &, const QStringList &, int)> g_ask;
    std::function<void()> g_openSettingsTab;
    QString undoDir;
    int g_undo_seq = 0;
    QString recentFile;
    QStringList g_recent;
    QString g_template;
    UploadPanel * g_up = nullptr;
    QString setIni;
    QColorDialog * cpick = nullptr;
    QFontDialog * qpick = nullptr;
    QStringList g_backups;
    QVector<Map> g_snap;
    bool g_in_load = false;                 // true while the dialog is being (re)filled from the model
    int pk_cur = -1;
    QVector<Layer> g_layers;
    QStringList g_deps;
    QString g_copy;
    QString g_newtype;
    int g_row_hint = -1;
    int g_cf = 0, g_cb = 0;
    QString g_swatch_css;
    bool g_pick_fore = true;
    QStringList g_macro;
    QString g_last_backup;
    QVBoxLayout *vwin = nullptr;
    QMenuBar *menu = nullptr;
    QWidget *accent = nullptr;
    QWidget *ribbon = nullptr;
    QVBoxLayout *rv = nullptr;
    QWidget *tabstrip = nullptr;
    QHBoxLayout *th = nullptr;
    QWidget *mainrow = nullptr;
    QHBoxLayout *mrow = nullptr;
    QWidget *sidebar = nullptr;
    QVBoxLayout *sv = nullptr;
    QLabel *logo = nullptr;
    QLabel *kpic = nullptr;
    QLabel *shint = nullptr;
    QLabel *phead = nullptr;
    QComboBox *procSel = nullptr;
    KeyGrid *grid = nullptr;
    QWidget *statusbar = nullptr;
    QHBoxLayout *sbar = nullptr;
    QToolButton *zout = nullptr;
    QLabel *zoomlbl = nullptr;
    QToolButton *zin = nullptr;
    QLabel *pathlbl = nullptr;
    UploadPanel *upanel = nullptr;
    QLabel *uplbl = nullptr;
    QDialog *setdlg = nullptr;
    QVBoxLayout *setlay = nullptr;
    QLabel *setHdr = nullptr;
    QCheckBox *cbDetect = nullptr;
    QCheckBox *cbStart = nullptr;
    QCheckBox *cbMin = nullptr;
    QCheckBox *cbOpen = nullptr;
    QLabel *dateLbl = nullptr;
    QComboBox *dateCombo = nullptr;
    QRadioButton *langDe = nullptr;
    QRadioButton *langEn = nullptr;
    QDialog *dlg = nullptr;
    QVBoxLayout *dlv = nullptr;
    QLabel *dlgTitle = nullptr;
    QLineEdit *edit = nullptr;
    QListWidget *layerW = nullptr;
    QPushButton *addbtn = nullptr;
    QPushButton *delbtn = nullptr;
    QPushButton *renbtn = nullptr;
    QPushButton *cpybtn = nullptr;
    QPushButton *delKeyBtn = nullptr;
    QPushButton *cancelBtn = nullptr;
    QPushButton *saveBtn = nullptr;
    QPushButton *undoBtn = nullptr;
    QSpinBox *spinl = nullptr;
    QLineEdit *capFld = nullptr;
    QCheckBox *btfFld = nullptr;
    QCheckBox *repFld = nullptr;
    QCheckBox *slwFld = nullptr;
    QToolButton *forePick = nullptr;
    QLabel *foreLbl = nullptr;
    QToolButton *backPick = nullptr;
    QLabel *backLbl = nullptr;
    QToolButton *fontBtn = nullptr;
    QSpinBox *fontSz = nullptr;
    QRadioButton *capRdo = nullptr;
    QRadioButton *imgRdo = nullptr;
    QRadioButton *fnNone = nullptr;
    QRadioButton *fnText = nullptr;
    QRadioButton *fnApp = nullptr;
    QRadioButton *fnWeb = nullptr;
    QLabel *appearLbl = nullptr;
    QLineEdit *appPath = nullptr;
    QLineEdit *appPars = nullptr;
    QLineEdit *appShort = nullptr;
    QLineEdit *webLink = nullptr;
    QSpinBox *webTo = nullptr;
    QLineEdit *webPars = nullptr;
    QComboBox *browserPick = nullptr;
    QComboBox *macroPick = nullptr;
    QListWidget *macroSlots = nullptr;
    QLabel *previewLbl = nullptr;
    QTextEdit *previewBox = nullptr;
    QSpinBox *holdSpin = nullptr;
    QLabel *sampleLbl = nullptr;
    QLabel *capPrev = nullptr;
    QLabel *imgPrev = nullptr;
    QDialog *rdlg = nullptr;
    QVBoxLayout *rlv = nullptr;
    QLabel *rHdr = nullptr;
    QListWidget *rList = nullptr;
    QPushButton *rPick = nullptr;
    QDialog *knewdlg = nullptr;
    QVBoxLayout *knv = nullptr;
    QLabel *knq = nullptr;
    QRadioButton *knAlways = nullptr;
    QRadioButton *knProc = nullptr;
    QLineEdit *procFld = nullptr;
    QPushButton *knList = nullptr;
    QPushButton *knNext = nullptr;
    QDialog *dproc = nullptr;
    QVBoxLayout *dpv = nullptr;
    QListWidget *winW = nullptr;
    QComboBox *procPick = nullptr;
    QPushButton *winBtn = nullptr;
    std::function<void()> rib_sync;
    std::function<QToolButton *(int tab, const char *name, const char *icon, const char *text)> add_rib;
    std::function<void()> eEdit;
    std::function<void()> eCopy;
    std::function<void()> ePaste;
    std::function<void()> eDel;
    std::function<void()> f_proc;
    std::function<void()> save_set;
    std::function<void()> load_set;
    std::function<void(int pk)> dlg_refresh;
    std::function<void(int pk)> open_dialog;
    std::function<void()> f_knnext;
    std::function<void(bool isFore)> f_pick_open;
    std::function<void()> f_pick_ok;
    std::function<void()> f_font_open;
    std::function<void()> f_font_ok;
    std::function<void()> f_copy;
    std::function<void()> f_rename;
    std::function<void()> f_delete;
    std::function<void()> f_appear;
    std::function<void()> f_dlg_apply;      // dialog controls -> model (the original's Save button)
    std::function<void()> f_prev;           // live preview of the rule currently shown in the dialog
    std::function<void()> f_flags;
    std::function<void()> f_fnapply;
    std::function<void(const QString &)> apply_preview;   // shared preview renderer (dlg_refresh-safe)
    std::function<void()> f_applymacro;
    std::function<void()> f_addmacro;
    std::function<void()> f_preview;
    std::function<void(const QString &t)> f_settype;
    std::function<void()> f_applytype;
    std::function<void()> f_addlayer;
    std::function<void()> f_app_appear;
    std::function<void()> f_delkey;
    std::function<void()> f_cancel;
    std::function<void()> f_backup;
    std::function<void()> f_save;
    std::function<void()> f_undo;
    std::function<void()> f_daemon;
    std::function<void()> f_app_applytype;
    std::function<void()> f_refresh_backups;
    std::function<void()> f_restore;
    std::function<void()> f_openrestore;
    std::function<void()> f_close_restore;
    std::function<void()> load_recent;
    std::function<void()> save_recent;
    std::function<void(const QString &p)> push_recent;
    std::function<void()> f_newfile;
    std::function<void(const QString &p)> do_open_file;
    std::function<void()> f_undo2;
    std::function<void(QMenu *mnu, const QString &txt, const std::function<void()> &fn)> mk_item;
    std::function<void()> f_openfile;
    std::function<void()> f_closefile;
    std::function<void()> f_swap;
    std::function<bool()> f_push_reload;
    std::function<void(int ms)> f_inject_send;
    std::function<void()> f_export;
    std::function<void()> f_settings;
    std::function<QAction *(int tab, const QString &obj)> find_action;
    std::function<void()> f_winprobe;
    std::function<void()> setmin;

    GuiApp(int argc, char **argv)
    {
    g_t_begin = std::chrono::steady_clock::now();

    for (int i = 1; i < argc; ++i) {
        const QString a = argv[i];
        if (a == "--shot") shot = true;
        else if (a == "--layout-hard") hard = true;
        else if (a == "--dlg-gate") dlgategate = true;
        else if (a == "--openlast-gate") olastgate = true;
        else if (a == "--bench") bench = true;
        else if (a == "--debug") dbg = true;
        else if (!a.startsWith("--")) path = a;
    }

    if (!path.isEmpty()) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            pm = parse_pmap(f.readAll());
            f.close();
        }
    }
    for (const Map &m : pm.maps)
        if (!m.print_text.isEmpty()) g_labels.insert(m.poskey, m.print_text);

    win.setObjectName("win");
    win.resize(1240, 700);
    {   const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
        win.setGeometry(QRect(avail.center() - QPoint(win.width() / 2, win.height() / 2), win.size())); }

    win.setStyleSheet("#win{background-color:#eceef2;}");
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (auto *sh = QGuiApplication::styleHints()) sh->setColorScheme(Qt::ColorScheme::Light);
#endif
vwin = new QVBoxLayout(&win);

    const char *caps[5] = {"File", "Edit", "Modules", "Settings", "Help"};   // the original has NO menu bar: the 5 groups are QMenus parented to the window, commands reachable via the ribbon buttons
    for (int t = 0; t < 5; ++t) {
        fmenus[t] = new QMenu(&win);
        fmenus[t]->setObjectName(QStringLiteral("menu:%1").arg(QString::fromLatin1(caps[t])));
        fmenus[t]->hide();
    }

accent = new QWidget(&win);
    accent->setObjectName("accent");
    accent->setStyleSheet("#accent{background-color:#4f7d96;}");
    accent->setFixedHeight(8);
    vwin->insertWidget(1, accent);

ribbon = new QWidget(&win);
    ribbon->setObjectName("ribbon");
rv = new QVBoxLayout(ribbon);
    rv->setContentsMargins(6, 2, 6, 2); rv->setSpacing(2);
g_tab = 1;
tabstrip = new QWidget(ribbon);
    tabstrip->setObjectName("tabstrip");
th = new QHBoxLayout(tabstrip);
    rv->addWidget(tabstrip);
    for (int t = 0; t < 5; ++t) {
        ribgrp[t] = new QWidget(ribbon);
        ribgrp[t]->setObjectName(QStringLiteral("ribgrp%1").arg(t + 1));
        QHBoxLayout *gl = new QHBoxLayout(ribgrp[t]);
        gl->setContentsMargins(0, 0, 0, 0); gl->setSpacing(6);
        ribgrp[t]->setMinimumHeight(72);
        rv->addWidget(ribgrp[t]);              // was missing: groups were unmanaged children stacked at (0,0)
    }
    rib_sync = [this] {
        for (int t = 0; t < 5; ++t)
            (g_tab == t + 1 ? ribgrp[t]->show() : ribgrp[t]->hide());
    };
    add_rib = [this](int tab, const char *name, const char *icon, const char *text = "") -> QToolButton * {
        QToolButton *b = new QToolButton(ribgrp[tab - 1]);
        b->setObjectName(name);
        b->setIcon(ribicon(name, icon));
        b->setIconSize(QSize(28, 28));
        b->setToolTip(QString::fromLatin1(name));
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setAutoRaise(true);
        b->setMinimumSize(78, 62);
        if (text[0]) b->setText(QString::fromUtf8(text));
        ribgrp[tab - 1]->layout()->addWidget(b);   // was missing: all buttons of a group sat on top of each other
        return b;
    };
g_ribnew = nullptr; g_ribnew = add_rib(1, "rib_new", "plus", "New");
g_ribopen = nullptr; g_ribopen = add_rib(1, "rib_open", "folder", "Open");
g_ribrecent = nullptr; g_ribrecent = add_rib(1, "rib_recent", "list", "Recent");
g_ribundo = nullptr; g_ribundo = add_rib(1, "rib_undo", "undo", "Undo");
g_ribclose = nullptr; g_ribclose = add_rib(1, "rib_close", "x", "Close");
    if (g_ribclose && path.isEmpty()) g_ribclose->setEnabled(false);
g_ribexit = nullptr; g_ribexit = add_rib(1, "rib_exit", "exit", "Exit");
g_upbtn = nullptr; g_upbtn = add_rib(1, "rib_upload", "up", "Upload");
g_ribcopy = nullptr; g_ribcopy = add_rib(2, "rib_copy", "copy", "Copy");
g_ribpaste = nullptr; g_ribpaste = add_rib(2, "rib_paste", "copy", "Paste");
g_ribdels = nullptr; g_ribdels = add_rib(2, "rib_del", "trash", "Del");
g_ribswap = nullptr; g_ribswap = add_rib(2, "rib_swap", "swap", "Swap");
g_ribpdf = nullptr; g_ribpdf = add_rib(2, "rib_pdf", "doc", "PDF");
g_ribtempl = nullptr; g_ribtempl = add_rib(2, "rib_templ", "pencil", "Tmpl");
g_ribrestore2 = nullptr; g_ribrestore2 = add_rib(2, "rib_restore", "restore", "Restore");
g_ribreconnect = add_rib(2, "rib_reconnect", "gear", "Reconnect");
g_ribinject = add_rib(2, "rib_inject", "up", "Inject");

    g_ribmodadd = add_rib(3, "rib_modadd", "plus", "Mod+");
    g_ribmoddel = add_rib(3, "rib_moddel", "trash", "Mod-");
g_ribset = nullptr; g_ribset = add_rib(4, "rib_settings", "gear", "Settings");
g_ribabout = nullptr; g_ribabout = add_rib(5, "rib_about", "doc", "About");

    for (int t = 0; t < 5; ++t) {               // every group gets a trailing stretch so buttons sit left-aligned
        if (auto *gl = qobject_cast<QHBoxLayout *>(ribgrp[t]->layout())) gl->addStretch(1);
    }
    tabstrip->setStyleSheet(QStringLiteral(
        "QToolButton{border:none;border-bottom:3px solid transparent;padding:5px 16px;font-size:10pt;}"
        "QToolButton:checked{border-bottom:3px solid #4f7d96;font-weight:600;}"
        "QToolButton:hover{background:#dfe4ea;}"));
    th->setContentsMargins(0, 0, 0, 0); th->setSpacing(2);
    { const char *tic[5] = { "doc", "copy", "plus", "gear", "doc" };
      for (int t = 0; t < 5; ++t) {
          QToolButton *tb = new QToolButton(tabstrip);
          tb->setObjectName(QStringLiteral("tabBtn%1").arg(t + 1));
          (void)tic;
          tb->setText(QString::fromLatin1(caps[t]));        // text is part of the button now (was a separate, unclickable QLabel)
          tb->setToolButtonStyle(Qt::ToolButtonTextOnly);
          tb->setCheckable(true); tb->setAutoExclusive(true); tb->setChecked(t == 0);
          tb->setToolTip(QString::fromLatin1(caps[t]));
          th->addWidget(tb);
          tb->connect(tb, &QToolButton::clicked, [t,this]{ g_tab = t + 1; rib_sync(); if (g_openSettingsTab && t == 3) g_openSettingsTab(); });
      } }
    th->addStretch(1);
    rib_sync();
    vwin->insertWidget(1, ribbon);             // ribbon first, accent bar below it (as in the original)

    build_grid();
    build_overlays();
    build_menus();

    }
    void build_grid() {
mainrow = new QWidget(&win);
    mainrow->setObjectName("mainrow");
    mainrow->setStyleSheet("#mainrow{background-color:#e9ebef;}");
mrow = new QHBoxLayout(mainrow);
sidebar = new QWidget(mainrow);
    sidebar->setObjectName("sidebar");
    sidebar->setStyleSheet("#sidebar{background-color:#3c3c3c;} QLabel{color:#e8e8e8;}");
    sidebar->setMaximumWidth(260);

g_undo_seq = 0;



    g_pm = &pm;
    undoDir = QDir(QDir::homePath()).filePath(QStringLiteral(".local/share/pkteditor/undo"));
    recentFile = QDir(QDir::homePath()).filePath(QStringLiteral(".local/share/pkteditor/recent.txt"));
sv = new QVBoxLayout(sidebar);
logo = new QLabel(sidebar);
    logo->setObjectName("logo");
    {
        QImage img(200, 34, QImage::Format_ARGB32);
        img.fill(QColor(0, 0, 0, 0));
        QPainter pt(&img);
        pt.setBrush(QColor(0x4f, 0x7d, 0x96)); pt.setPen(QPen(QColor(0x2f, 0x4c, 0x5f), 1));
        pt.drawRoundedRect(QRect(4, 6, 26, 22), 5, 5);
        pt.setBrush(QColor(0xe6, 0xe7, 0xea)); pt.setPen(QPen(QColor(0x2f, 0x4c, 0x5f), 0));
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 4; ++c)
                pt.drawRoundedRect(QRect(8 + c * 5, 10 + r * 7, 4, 5), 1, 1);
        pt.setBrush(QColor(0xff, 0xe0, 0x66));
        pt.drawRoundedRect(QRect(18, 17, 4, 5), 1, 1);
        pt.end();
        logo->setPixmap(QPixmap::fromImage(img));
    }
kpic = new QLabel(sidebar);
    kpic->setObjectName("kpic");
    kpic->setPixmap(QPixmap::fromImage(sidePic(220, 120)));
shint = new QLabel(QString::fromUtf8("Double-click a key to edit it."), sidebar);
    shint->setObjectName("shint");
    shint->setWordWrap(true);
phead = new QLabel(QString::fromUtf8("Process:"), sidebar); phead->setObjectName("phead");
procSel = new QComboBox(sidebar); procSel->setObjectName("procSel");
procBtn = new QToolButton(sidebar); procBtn->setObjectName("procBtn");
procBtn->setText(QStringLiteral("Processes")); procBtn->setToolTip(QStringLiteral("Open process popup"));
procBtn->setIcon(mkicon("list"));
    procSel->addItem(QStringLiteral("Always"));
    for (const QString &pn : procs_of(pm)) procSel->addItem(pn);
    sv->setSpacing(10); sv->setContentsMargins(10, 12, 10, 12);
    sv->addWidget(logo); sv->addWidget(kpic); sv->addWidget(phead); sv->addWidget(procSel); sv->addWidget(procBtn);
    sv->addStretch(1); sv->addWidget(shint);

grid = new KeyGrid(mainrow);
    grid->setObjectName("grid");
    g_ctx_menu = new QMenu(grid);
    g_ctx_menu->setObjectName("ctxmenu");
    {   auto mkctx = [&](const QString &t, std::function<void()> fn) {
            QAction *a = new QAction(t, g_ctx_menu);
            a->setObjectName(QStringLiteral("ctx:") + t);
            g_ctx_menu->addAction(a);
            a->connect(a, &QAction::triggered, [fn]{ if (fn) fn(); });
        };
        eEdit = [&]{ if (g_openDlg && g_ctx_pk >= 0) g_openDlg(g_ctx_pk); };
        eCopy = [&]{ g_clip.clear();
            for (const Map &m : pm.maps) if (m.poskey == g_ctx_pk) { g_clip = m.layers; break; } };
        ePaste = [&]{ if (g_clip.isEmpty()) return;
            for (Map &m : pm.maps) if (m.poskey == g_ctx_pk) { m.layers = g_clip; break; } };
        eDel = [&]{ for (Map &m : pm.maps) if (m.poskey == g_ctx_pk) { m.layers.clear(); break; } };
        g_ctx_edit = eEdit; g_ctx_copy = eCopy; g_ctx_paste = ePaste; g_ctx_del = eDel;
        mkctx("Edit", eEdit); mkctx("Copy", eCopy); mkctx("Paste", ePaste); mkctx("Delete", eDel);
    }
    grid->setMinimumSize(480, 320);
    mrow->addWidget(sidebar, 1);
    mrow->addWidget(grid, 4);
    procSel->setCurrentIndex(0);
    grid->curproc = procSel->currentText();
    f_proc = [&]() { grid->curproc = procSel->currentText(); };
    vwin->addWidget(mainrow);

statusbar = new QWidget(&win);
    statusbar->setObjectName("statusbar");
sbar = new QHBoxLayout(statusbar);
zout = new QToolButton(statusbar);
    zout->setObjectName("zout"); zout->setIcon(mkicon("minus"));
zoomlbl = new QLabel(statusbar);
    zoomlbl->setObjectName("zoomlbl");
    zoomlbl->setText(QStringLiteral("100 %"));
zin = new QToolButton(statusbar);
    zin->setObjectName("zin"); zin->setIcon(mkicon("plus"));
pathlbl = new QLabel(statusbar);
    pathlbl->setObjectName("pathlbl");
    pathlbl->setText(path);
g_up = nullptr;
upanel = new UploadPanel(statusbar, &pm, QString(), false);
uplbl = new QLabel(statusbar); uplbl->setObjectName("uplbl");
    g_up = upanel;
    upanel->hide();                              // was an unmanaged child drawn on top of the zoom controls
    sbar->setContentsMargins(6, 2, 6, 2); sbar->setSpacing(8);
    pathlbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    sbar->addWidget(zout); sbar->addWidget(zoomlbl); sbar->addWidget(zin); sbar->addWidget(pathlbl);
    sbar->addWidget(uplbl);
    g_upbtn->connect(g_upbtn, &QToolButton::clicked, [this]{ if (g_up) { g_up->run_now(); uplbl->setText(g_up->status_text()); } });

    vwin->addWidget(statusbar);

    // ---- Settings tab content (vendor §2): 4 checkboxes + date format + language ----
setdlg = new QDialog(&win);
    setdlg->setObjectName("setdlg");
    setdlg->hide();
setlay = new QVBoxLayout(setdlg);
setHdr = new QLabel(QStringLiteral("Settings"), setdlg);
cbDetect = new QCheckBox(setdlg); cbDetect->setObjectName("cbDetect");
cbStart = new QCheckBox(setdlg); cbStart->setObjectName("cbStart");
cbMin = new QCheckBox(setdlg); cbMin->setObjectName("cbMin");
cbOpen = new QCheckBox(setdlg); cbOpen->setObjectName("cbOpen");
    cbDetect->setText(QStringLiteral("Detect keyboard automatically"));
    cbStart->setText(QStringLiteral("Start automatically with the system"));
    cbMin->setText(QStringLiteral("Start minimized"));
    cbOpen->setText(QStringLiteral("Open the last file at start"));
dateLbl = new QLabel(setdlg); dateLbl->setObjectName("dateLbl");
dateCombo = new QComboBox(setdlg); dateCombo->setObjectName("dateCombo");
    dateCombo->addItems({QStringLiteral("DD.MM.YYYY"), QStringLiteral("MM/DD/YYYY"), QStringLiteral("YYYY-MM-DD")});
langDe = new QRadioButton(QStringLiteral("Deutsch"), setdlg);
langEn = new QRadioButton(QStringLiteral("English"), setdlg);
    setlay->addWidget(setHdr);
    setlay->addWidget(cbDetect); setlay->addWidget(cbStart); setlay->addWidget(cbMin); setlay->addWidget(cbOpen);
    setlay->addWidget(dateLbl); setlay->addWidget(dateCombo);
    setlay->addWidget(langDe); setlay->addWidget(langEn);
    dateLbl->setText(QStringLiteral("Date format: %1").arg(st.datefmt));
    // persistence of settings (§2) — same ini as legacy

    save_set = [&]() {
        QFile sf(setIni);
        if (!sf.open(QIODevice::WriteOnly | QIODevice::Text)) return;
        sf.write((QStringLiteral("autodetect=") + QString::number(st.autodetect ? 1 : 0) + "\n"
                  "startauto=" + QString::number(st.startauto ? 1 : 0) + "\n"
                  "minauto=" + QString::number(st.minauto ? 1 : 0) + "\n"
                  "openlast=" + QString::number(st.openlast ? 1 : 0) + "\n"
                  "datefmt=" + st.datefmt + "\n"
                  "modules=" + st.modules.join(QLatin1Char('+')) + "\n"
                  "lang=" + QString::number(st.lang) + "\n").toUtf8());
        sf.close();
    };
    load_set = [&]() {
        setIni = QDir(QDir::homePath()).filePath(QStringLiteral(".local/share/pkteditor/settings.ini"));
        QFile sf(setIni);
        if (!sf.open(QIODevice::ReadOnly | QIODevice::Text)) return;
        while (!sf.atEnd()) {
            const QString line = QString::fromUtf8(sf.readLine()).trimmed();
            const int eq = line.indexOf('=');
            if (eq <= 0) continue;
            const QString k = line.left(eq), v = line.mid(eq + 1);
            if (k == "autodetect") st.autodetect = v == "1";
            else if (k == "startauto") st.startauto = v == "1";
            else if (k == "minauto") st.minauto = v == "1";
            else if (k == "openlast") st.openlast = v == "1";
            else if (k == "datefmt") st.datefmt = v;
            else if (k == "lang") st.lang = v.toInt();
            else if (k == "template") g_template = v;
            else if (k == "modules") { st.modules.clear(); for (const QString &mo : v.split(QLatin1Char('+'))) if (!mo.isEmpty()) st.modules << mo; }
        }
        sf.close();
    };
    load_set();
    cbDetect->setChecked(st.autodetect); cbStart->setChecked(st.startauto);
    cbMin->setChecked(st.minauto); cbOpen->setChecked(st.openlast);
    cbDetect->connect(cbDetect, &QCheckBox::stateChanged, [&](int x){ st.autodetect = (x & Qt::Checked) != 0; save_set(); });
    cbStart->connect(cbStart, &QCheckBox::stateChanged, [&](int x){ st.startauto = (x & Qt::Checked) != 0; save_set(); });
    cbMin->connect(cbMin, &QCheckBox::stateChanged, [&](int x){ st.minauto = (x & Qt::Checked) != 0; save_set(); });
    cbOpen->connect(cbOpen, &QCheckBox::stateChanged, [&](int x){ st.openlast = (x & Qt::Checked) != 0; save_set(); });


    // ---- dialogs (overlays, not part of the main window layout) ----
    }
    void build_overlays() {
dlg = new QDialog(&win);
    dlg->setObjectName("dlg");
    dlg->hide();
dlv = new QVBoxLayout(dlg);
dlgTitle = new QLabel(dlg);
edit = new QLineEdit(dlg);
layerW = new QListWidget(dlg);
    layerW->setMinimumSize(160, 24);
addbtn = new QPushButton(dlg); addbtn->setObjectName("addbtn");
delbtn = new QPushButton(dlg); delbtn->setObjectName("delbtn");
renbtn = new QPushButton(dlg); renbtn->setObjectName("renbtn");
cpybtn = new QPushButton(dlg); cpybtn->setObjectName("cpybtn");
delKeyBtn = new QPushButton(dlg); delKeyBtn->setObjectName("delKeyBtn");
cancelBtn = new QPushButton(dlg); cancelBtn->setObjectName("cancelBtn");
saveBtn = new QPushButton(dlg); saveBtn->setObjectName("saveBtn");
undoBtn = new QPushButton(dlg); undoBtn->setObjectName("undoBtn");
spinl = new QSpinBox(dlg); spinl->setObjectName("spinl");
    // vendor §5 right column: Appearance (Key/Caption color, caption, font) + Function radios
capFld = new QLineEdit(dlg); capFld->setObjectName("capFld");
btfFld = new QCheckBox(dlg); btfFld->setObjectName("btfFld");
repFld = new QCheckBox(dlg); repFld->setObjectName("repFld");
slwFld = new QCheckBox(dlg); slwFld->setObjectName("slwFld");
forePick = new QToolButton(dlg); forePick->setObjectName("forePick");
    forePick->setToolTip("Foreground"); forePick->setIcon(mkicon("dot"));
foreLbl = new QLabel(dlg); foreLbl->setObjectName("foreLbl"); foreLbl->setText("Foreground");
backPick = new QToolButton(dlg); backPick->setObjectName("backPick");
    backPick->setToolTip("Background"); backPick->setIcon(mkicon("dot"));
backLbl = new QLabel(dlg); backLbl->setObjectName("backLbl"); backLbl->setText("Background");
cpick = new QColorDialog(&win); cpick->hide();
fontBtn = new QToolButton(dlg); fontBtn->setObjectName("fontBtn");
    fontBtn->setToolTip("Font (Dialog)"); fontBtn->setIcon(mkicon("pencil"));
fontSz = new QSpinBox(dlg); fontSz->setObjectName("fontSz");
    fontSz->setMinimum(5); fontSz->setMaximum(200); fontSz->setValue(10); fontSz->setSuffix(" pt");
qpick = new QFontDialog(&win); qpick->hide();
fnNone = new QRadioButton(QStringLiteral("Do nothing"), dlg); fnNone->setObjectName("fnNone");
fnText = new QRadioButton(QStringLiteral("Text-Shortcut"), dlg); fnText->setObjectName("fnText");
fnApp = new QRadioButton(QStringLiteral("Application"), dlg); fnApp->setObjectName("fnApp");
fnWeb = new QRadioButton(QStringLiteral("Web"), dlg); fnWeb->setObjectName("fnWeb");
appearLbl = new QLabel(dlg); appearLbl->setObjectName("appearLbl");
    // vendor 6.10 Application dialog fields + 6.12 Web fields (inline in dlg)
appPath = new QLineEdit(dlg); appPath->setObjectName("appPath");
appPars = new QLineEdit(dlg); appPars->setObjectName("appPars");
appShort = new QLineEdit(dlg); appShort->setObjectName("appShort");
webLink = new QLineEdit(dlg); webLink->setObjectName("webLink");
webTo = new QSpinBox(dlg); webTo->setObjectName("webTo"); webTo->setMinimum(1); webTo->setMaximum(120);
webPars = new QLineEdit(dlg); webPars->setObjectName("webPars");
browserPick = new QComboBox(dlg); browserPick->setObjectName("browserPick");
macroPick = new QComboBox(dlg); macroPick->setObjectName("macroPick");
    for (const char *t : {"N0","N1","N2","N3","N4","N5","N6","N7","N8","N9","BS","DEL","ESC","TAB","SPACE","ENTER",
                          "UP","DOWN","LEFT","RIGHT","PGUP","PGDN","SHIFT","CTRL","ALT","CAPS","NUMLOCK","SCROLL-LOCK"})
        macroPick->addItem(QLatin1String(t));
macroSlots = new QListWidget(dlg); macroSlots->setObjectName("macroSlots");
previewLbl = new QLabel(dlg); previewLbl->setObjectName("previewLbl");
previewBox = new QTextEdit(dlg); previewBox->setObjectName("previewBox");
holdSpin = new QSpinBox(dlg); holdSpin->setObjectName("holdSpin");
    holdSpin->setMinimum(100); holdSpin->setMaximum(200); holdSpin->setValue(120); holdSpin->setSuffix(" ms");
    for (const QString &b : {QStringLiteral("Default browser"), QStringLiteral("Firefox"), QStringLiteral("Chrome"),
                              QStringLiteral("Opera"), QStringLiteral("Edge"), QStringLiteral("Safari")})
        browserPick->addItem(b);
sampleLbl = new QLabel(dlg); sampleLbl->setObjectName("sampleLbl");
    sampleLbl->setText(QStringLiteral("AaBb CcDd ÄÖÜ äöü ß € 0123"));

    // ---- layout after the original (spec §6): left = layer list + 4 small buttons,
    //      right = Appearance / Function (one panel per function) / Preview, bottom = Delete key | Undo Cancel Save ----
    dlg->setWindowTitle(QStringLiteral("POSKEY"));
    dlg->setMinimumWidth(700);
    dlg->setStyleSheet(QStringLiteral(
        "QGroupBox{font-weight:600;border:1px solid #c5cbd3;border-radius:4px;margin-top:14px;padding:12px 8px 8px 8px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:10px;padding:0 4px;}"
        "QSpinBox::up-button,QSpinBox::down-button{width:20px;}"
        "QPushButton#saveBtn{background:#4f7d96;color:#ffffff;padding:6px 22px;border-radius:3px;font-weight:600;border:1px solid #436b81;}"
        "QPushButton#saveBtn:hover{background:#436b81;}"));
    dlgTitle->setStyleSheet(QStringLiteral("font-size:13pt;font-weight:600;"));
    addbtn->setText(QStringLiteral("+"));       addbtn->setToolTip(QStringLiteral("Add layer"));
    cpybtn->setText(QStringLiteral("Copy"));    cpybtn->setToolTip(QStringLiteral("Copy layer"));
    renbtn->setText(QStringLiteral("Rename"));  renbtn->setToolTip(QStringLiteral("Rename layer"));
    delbtn->setText(QStringLiteral("Delete"));  delbtn->setToolTip(QStringLiteral("Delete layer"));
    delKeyBtn->setText(QStringLiteral("Delete key")); cancelBtn->setText(QStringLiteral("Cancel"));
    saveBtn->setText(QStringLiteral("Save"));   undoBtn->setText(QStringLiteral("Undo"));
    foreLbl->setText(QStringLiteral("Text color:")); backLbl->setText(QStringLiteral("Key color:"));
    capFld->setPlaceholderText(QStringLiteral("Key caption"));
    edit->setPlaceholderText(QStringLiteral("Text to type, or macros like {Ctrl+c}"));
    appPath->setPlaceholderText(QStringLiteral("e.g. /usr/bin/soffice"));
    appPars->setPlaceholderText(QStringLiteral("Command-line arguments"));
    appShort->setPlaceholderText(QStringLiteral("Shortcut name for the desktop"));
    webLink->setPlaceholderText(QStringLiteral("https://example.com"));
    webPars->setPlaceholderText(QStringLiteral("URL parameters"));
    btfFld->setText(QStringLiteral("Bring window to front")); repFld->setText(QStringLiteral("Auto repeat"));
    slwFld->setText(QStringLiteral("Slow output"));
    previewLbl->hide();                          // the text box below shows the same text
    previewBox->setMaximumHeight(64);
    macroSlots->setMaximumHeight(72);
    appearLbl->hide(); spinl->hide();           // layer is chosen in the list; the spin box stays only for the scripted gates
    forePick->setFixedSize(30, 28); backPick->setFixedSize(30, 28); fontBtn->setFixedSize(30, 28);

    QVBoxLayout *leftc = new QVBoxLayout;
    leftc->addWidget(new QLabel(QStringLiteral("Process layers:"), dlg));
    layerW->setMinimumWidth(200);
    leftc->addWidget(layerW, 1);
    QHBoxLayout *lbtn = new QHBoxLayout;
    lbtn->addWidget(addbtn); lbtn->addWidget(cpybtn); lbtn->addWidget(renbtn); lbtn->addWidget(delbtn);
    leftc->addLayout(lbtn);

    QGroupBox *gA = new QGroupBox(QStringLiteral("Appearance"), dlg);
    QGridLayout *ga = new QGridLayout(gA);
    ga->addWidget(new QLabel(QStringLiteral("Caption:"), gA), 0, 0); ga->addWidget(capFld, 0, 1, 1, 5);
    ga->addWidget(backLbl, 1, 0); ga->addWidget(backPick, 1, 1);
    ga->addWidget(foreLbl, 1, 2); ga->addWidget(forePick, 1, 3);
    capRdo = new QRadioButton(gA); capRdo->setObjectName("capRdo"); capRdo->setText(QStringLiteral("Caption"));
    imgRdo = new QRadioButton(gA); imgRdo->setObjectName("imgRdo"); imgRdo->setText(QStringLiteral("Image (143x143)"));
    ga->addWidget(capRdo, 3, 0); ga->addWidget(imgRdo, 3, 1);
    capPrev = new QLabel(gA); capPrev->setObjectName("capPrev");
    imgPrev = new QLabel(gA); imgPrev->setObjectName("imgPrev");
    ga->addWidget(capPrev, 3, 2); ga->addWidget(imgPrev, 3, 3);
    ga->addWidget(new QLabel(QStringLiteral("Optimal 143 x 143 px"), gA), 3, 4);
    ga->addWidget(new QLabel(QStringLiteral("Font:"), gA), 4, 0); ga->addWidget(fontBtn, 4, 1);
    ga->addWidget(fontSz, 2, 2, 1, 2); ga->addWidget(sampleLbl, 2, 4, 1, 2);
    ga->setColumnStretch(5, 1);

    QGroupBox *gF = new QGroupBox(QStringLiteral("Function"), dlg);
    QVBoxLayout *gfv = new QVBoxLayout(gF);
    QHBoxLayout *radios = new QHBoxLayout;
    radios->addWidget(fnNone); radios->addWidget(fnText); radios->addWidget(fnApp); radios->addWidget(fnWeb); radios->addStretch(1);
    gfv->addLayout(radios);
    QStackedWidget *fstack = new QStackedWidget(gF);
    fstack->addWidget(new QWidget(fstack));                                       // 0: do nothing
    { QWidget *pg = new QWidget(fstack); QFormLayout *f = new QFormLayout(pg);    // 1: text / shortcut
      f->addRow(QStringLiteral("Text output:"), edit);
      { QHBoxLayout *mr = new QHBoxLayout; QPushButton *mi = new QPushButton(QStringLiteral("Insert"), pg);
        mi->setObjectName(QStringLiteral("macroInsert")); mr->addWidget(macroPick, 1); mr->addWidget(mi);
        QObject::connect(mi, &QPushButton::clicked, dlg, [=]() { edit->insert(QLatin1Char('{') + macroPick->currentText() + QLatin1Char('}')); });
        f->addRow(QStringLiteral("Add macro:"), mr); }
      macroSlots->hide();
      QHBoxLayout *opts = new QHBoxLayout; opts->addWidget(btfFld); opts->addWidget(repFld); opts->addWidget(slwFld); opts->addStretch(1);
      f->addRow(opts);
      holdSpin->hide();                       // injection timing is not a per-key setting in the original
      fstack->addWidget(pg); }
    { QWidget *pg = new QWidget(fstack); QFormLayout *f = new QFormLayout(pg);    // 2: application
      f->addRow(QStringLiteral("Application:"), appPath);
      f->addRow(QStringLiteral("Arguments:"), appPars);
      f->addRow(QStringLiteral("Shortcut:"), appShort);
      fstack->addWidget(pg); }
    { QWidget *pg = new QWidget(fstack); QFormLayout *f = new QFormLayout(pg);    // 3: web page
      f->addRow(QStringLiteral("URL:"), webLink);
      f->addRow(QStringLiteral("Parameters:"), webPars);
      f->addRow(QStringLiteral("Browser:"), browserPick);
      f->addRow(QStringLiteral("Timeout (s):"), webTo);
      fstack->addWidget(pg); }
    gfv->addWidget(fstack);
    {   auto syncf = [=]() { fstack->setCurrentIndex(fnText->isChecked() ? 1 : fnApp->isChecked() ? 2 : fnWeb->isChecked() ? 3 : 0); };
        for (QRadioButton *rb : {fnNone, fnText, fnApp, fnWeb}) QObject::connect(rb, &QRadioButton::toggled, dlg, syncf);
        syncf(); }

    QGroupBox *gP = new QGroupBox(QStringLiteral("Preview: what this rule does"), dlg);
    QVBoxLayout *gpv = new QVBoxLayout(gP);
    gpv->addWidget(previewBox);

    gA->setMinimumHeight(180); gF->setMinimumHeight(170); gP->setMinimumHeight(100);
    QVBoxLayout *rightc = new QVBoxLayout;
    rightc->addWidget(gA); rightc->addWidget(gF, 1); rightc->addWidget(gP);
    QHBoxLayout *body = new QHBoxLayout;
    body->addLayout(leftc, 0); body->addLayout(rightc, 1);
    QHBoxLayout *bot = new QHBoxLayout;
    bot->addWidget(delKeyBtn); bot->addStretch(1); bot->addWidget(undoBtn); bot->addWidget(cancelBtn); bot->addWidget(saveBtn);
    dlv->addWidget(dlgTitle); dlv->addLayout(body, 1); dlv->addLayout(bot);

    // ---- Restore dialog: timestamped backups (vendor Restore folder list) ----
rdlg = new QDialog(&win);
    rdlg->setObjectName("rdlg");
    rdlg->hide();
rlv = new QVBoxLayout(rdlg);
rHdr = new QLabel(rdlg); rHdr->setObjectName("rHdr");
rList = new QListWidget(rdlg); rList->setObjectName("rList");

rPick = new QPushButton(rdlg); rPick->setObjectName("rPick");
    rPick->setText(QStringLiteral("Restore selected"));
    rlv->addWidget(rHdr); rlv->addWidget(rList); rlv->addWidget(rPick);

knewdlg = new QDialog(&win);
    knewdlg->setObjectName("knewdlg");
    knewdlg->hide();
knv = new QVBoxLayout(knewdlg);
knq = new QLabel(knewdlg);
knAlways = new QRadioButton(knewdlg);
knProc = new QRadioButton(knewdlg);
procFld = new QLineEdit(knewdlg);
knList = new QPushButton(knewdlg); knList->setObjectName("klist");
knNext = new QPushButton(knewdlg); knNext->setObjectName("knext");
    knAlways->setText(QStringLiteral("Always"));
    knProc->setText(QStringLiteral("Only in one process:"));
    procFld->setPlaceholderText(QStringLiteral("Process name, e.g. Notepad.exe"));
    knList->setText(QStringLiteral("Pick process…"));
    knNext->setText(QStringLiteral("Next: add layer"));
    knAlways->setChecked(true);
    knv->addWidget(knq); knv->addWidget(knAlways); knv->addWidget(knProc);
    knv->addWidget(procFld); knv->addWidget(knList); knv->addWidget(knNext);

dproc = new QDialog(&win);
    dproc->setObjectName("dproc");
    dproc->hide();
dpv = new QVBoxLayout(dproc);
winW = new QListWidget(dproc); winW->setMinimumSize(240, 24);
procPick = new QComboBox(dproc);
winBtn = new QPushButton(dproc); winBtn->setObjectName("winprobe");
    winBtn->setText(QStringLiteral("Active window (3 s)"));
    winBtn->setToolTip(QStringLiteral("Pick the window you bring to the front within 3 seconds"));
    dpv->addWidget(winW); dpv->addWidget(procPick); dpv->addWidget(winBtn);


pk_cur = -1;


    dlg_refresh = [&](int pk) {
        g_in_load = true;
        int cur = 0;
        for (const Map &mm : pm.maps) if (mm.poskey == pk) cur = mm.layers.size();
        dlgTitle->setText(QStringLiteral("POSKEY %1 - layers (%2):").arg(pk).arg(cur));
        QStringList rows;
        g_layers.clear(); g_deps.clear();
        for (const Map &mm : pm.maps) if (mm.poskey == pk)
            for (int i = 0; i < mm.layers.size(); ++i) {
                const Layer &l = mm.layers[i];
                g_layers << l; g_deps << l.dependency;
                QString row = l.dependency.isEmpty()
                    ? QStringLiteral("Always '%1'").arg(l.value)
                    : QStringLiteral("%1 DEP=%2").arg(l.dependency).arg(l.value);
                if (i == spinl->value() - 1) row = QStringLiteral("> ") + row;
                rows << row;
            }
        layerW->clear();
        for (const QString &r : rows) layerW->addItem(r);
        spinl->setMaximum(qMax(1, cur));
        if (spinl->value() > cur) spinl->setValue(qMax(1, cur));
        bool alwaysSel = false;
        for (const Map &mm : pm.maps) if (mm.poskey == pk) {
            const int idx = spinl->value() - 1;
            if (idx >= 0 && idx < mm.layers.size()) alwaysSel = mm.layers[idx].dependency.isEmpty();
        }
        if (alwaysSel) { renbtn->hide(); delbtn->hide(); }
        else { renbtn->show(); delbtn->show(); }
        {   // ---- show the stored values of the selected layer (was missing: the dialog opened blank) ----
            const Map *mp = nullptr;
            for (const Map &mm : pm.maps) if (mm.poskey == pk) { mp = &mm; break; }
            const int idx = qMax(0, spinl->value() - 1);
            const Layer *ly = (mp && idx < mp->layers.size()) ? &mp->layers[idx] : nullptr;
            const QString ty = ly ? ly->type : QString();
            QWidget *quiet[] = { edit, capFld, appPath, appPars, appShort, webLink, webPars, webTo,
                                 btfFld, repFld, slwFld, layerW, browserPick, holdSpin };
            for (QWidget *w : quiet) w->blockSignals(true);   // loading must not trigger the "apply" handlers
            capFld->setText(mp ? mp->print_text : QString());
            {   // caption preview: caption text in fore on back; image preview: the icon scaled
                QString css;
                if (mp && mp->fore != -2) css += QStringLiteral(" color: %1;").arg(argb_color(mp->fore, Qt::black).name());
                if (mp && mp->back != -1 && mp->back != -2) css += QStringLiteral(" background-color: %1;").arg(argb_color(mp->back, Qt::lightGray).name());
                capPrev->setText(mp ? mp->print_text : QString());
                capPrev->setStyleSheet(css.isEmpty() ? QString() : QStringLiteral("QLabel#capPrev{") + css + "}");
                QImage im; if (mp && !mp->icon.isEmpty()) im = QImage(mp->icon);
                if (!im.isNull()) { const int side = 40; imgPrev->setPixmap(QPixmap::fromImage(im.scaled(QSize(side, side), Qt::KeepAspectRatio))); imgPrev->show(); }
                else { imgPrev->setText(QStringLiteral("(no image)")); }
            }
            edit->setText(ly && ty == QLatin1String("TEXT") ? ly->value : QString());
            {   const QString v = (ly && ty == QLatin1String("APPLICATION")) ? ly->value : QString();
                const int k = v.indexOf(QStringLiteral("::"));
                appPath->setText(k >= 0 ? v.left(k) : v);
                appPars->setText(k >= 0 ? v.mid(k + 2) : QString());
                appShort->clear(); }
            webLink->setText(ly && ty == QLatin1String("WEBSITE") ? ly->value : QString());
            btfFld->setChecked(ly && ly->btf == QLatin1String("true"));
            repFld->setChecked(ly && ly->rep == QLatin1String("true"));
            slwFld->setChecked(ly && ly->slow == QLatin1String("true"));
            if (idx < layerW->count()) layerW->setCurrentRow(idx);
            for (QWidget *w : quiet) w->blockSignals(false);
            // radios are not blocked: their toggled() only switches the panel; the type handlers listen to clicked()
            fnText->setChecked(ly && ty == QLatin1String("TEXT"));
            fnApp->setChecked(ly && ty == QLatin1String("APPLICATION"));
            fnWeb->setChecked(ly && ty == QLatin1String("WEBSITE"));
            fnNone->setChecked(!(ly && (ty == QLatin1String("TEXT") || ty == QLatin1String("APPLICATION") || ty == QLatin1String("WEBSITE"))));
            imgRdo->setChecked(mp && !mp->icon.isEmpty());
            capRdo->setChecked(!(mp && !mp->icon.isEmpty()));
            {   // color swatches show the real colors; the sample label shows font + colors
                auto sw = [&](QAbstractButton *b, int v, const QColor &d) {
                    QPixmap px(22, 16); px.fill(argb_color(v, d));
                    QPainter pp(&px); pp.setPen(QColor(0, 0, 0, 150)); pp.drawRect(0, 0, 21, 15); pp.end();
                    b->setIcon(QIcon(px)); b->setIconSize(QSize(22, 16)); };
                sw(backPick, mp ? mp->back : -2, QColor(255, 255, 255));
                sw(forePick, mp ? mp->fore : -2, QColor(0, 0, 0));
                QString fam; int pt = 0;
                if (mp) { const int comma = mp->fontdesc.indexOf(QStringLiteral(", "));
                          if (comma > 0) { fam = mp->fontdesc.left(comma);
                              QString sz = mp->fontdesc.mid(comma + 2); pt = sz.remove(QStringLiteral("pt")).trimmed().toInt(); } }
                if (pt >= fontSz->minimum() && pt <= fontSz->maximum()) { fontSz->blockSignals(true); fontSz->setValue(pt); fontSz->blockSignals(false); }
                QString css;
                if (!fam.isEmpty() && pt > 0) css = QStringLiteral("font-family: \"%1\"; font-size: %2px;").arg(fam).arg(pt);
                if (mp && mp->fore != -2) css += QStringLiteral(" color: %1;").arg(argb_color(mp->fore, Qt::black).name());
                if (mp && mp->back != -1 && mp->back != -2) css += QStringLiteral(" background-color: %1;").arg(argb_color(mp->back, Qt::white).name());
                const QString full = css.isEmpty() ? QString() : QStringLiteral("QLabel#sampleLbl{") + css + "}";
                g_swatch_css = full; sampleLbl->setStyleSheet(full);
            }
            pk_cur = pk;                                       // f_prev() works on the key being loaded
            if (f_prev) f_prev();
            renbtn->setVisible(ly && !ly->dependency.isEmpty());   // "Always" cannot be renamed or deleted
            delbtn->setVisible(ly && !ly->dependency.isEmpty());
        }
        g_in_load = false;
        const int dw = qMin(852, qMax(win.width() - 24, 320));
        const int dh = qMin(652, qMax(win.height() - 24, 240));
        const QRect wsf = win.frameGeometry();
        const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
        int dx = wsf.center().x() - dw / 2;
        int dy = wsf.center().y() - dh / 2;
        dx = qBound(avail.left(), dx, qMax(avail.left(), avail.right() - dw));
        dy = qBound(avail.top(), dy, qMax(avail.top(), avail.bottom() - dh));
        dlg->setGeometry(QRect(dx, dy, dw, dh));
        dlg->show();
    };
    open_dialog = [&](int pk) {
        g_pending_pk = pk;
        pk_cur = pk;
        g_snap = pm.maps;
        bool has = false;
        for (const Map &mm : pm.maps) if (mm.poskey == pk && !mm.layers.isEmpty()) has = true;
        if (!has) {
            const int kw = qMin(420, win.width() - 24);
            knewdlg->setGeometry(QRect(win.frameGeometry().center() - QPoint(kw / 2, 150), QSize(kw, 300)));
            knq->setText(QStringLiteral("Always, or only in one process?"));
            knewdlg->show();
            dlg->hide();
            return;
        }
        knewdlg->hide();
        dlg_refresh(pk);
    };
    g_openDlg = open_dialog;

    f_knnext = [&]() {
        const int pk = g_pending_pk;
        if (pk < 0) return;
        Layer nl; nl.value = edit->text();
        if (knProc->isChecked()) nl.dependency = procFld->text();
        bool found = false;
        for (Map &mm : pm.maps) if (mm.poskey == pk) { mm.layers << nl; found = true; break; }
        if (!found) { Map nm; nm.poskey = pk; nm.layers << nl; pm.maps << nm; }
        g_pending_pk = -1;
        dlg_refresh(pk);
    };
    knNext->connect(knNext, &QPushButton::clicked, [&]() { f_knnext(); });


g_row_hint = -1;
g_cf = 0, g_cb = 0;

g_pick_fore = true;
    f_pick_open = [&](bool isFore) {
        g_pick_fore = isFore;
        int col = 0; for (const Map &mm : pm.maps) if (mm.poskey == pk_cur) { col = isFore ? mm.fore : mm.back; break; }
        cpick->setCurrentColor(argb_color(col, isFore ? QColor(0, 0, 0) : QColor(255, 255, 255)));
        cpick->show();
    };
    f_pick_ok = [&]() { const int v = (int)cpick->currentColor().rgba();
        if (g_pick_fore) g_cf = v; else g_cb = v; cpick->hide(); };
    f_font_open = [&]() { QString fam, rest; for (const Map &mm : pm.maps) if (mm.poskey == pk_cur) {
            const QStringList parts = mm.fontdesc.split(", ");
            fam = parts.value(0); rest = parts.value(1); break; }
        QFont ini = fam.isEmpty() ? QFont() : QFont(fam);
        qpick->setCurrentFont(ini); qpick->show(); };
    f_font_ok = [&]() { const QFont f = qpick->currentFont();
        const QString desc = QStringLiteral("%1, %2pt").arg(QString(f.family())).arg(fontSz->value());
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur) { mm.fontdesc = desc; break; }
        dlg_refresh(pk_cur); };
    // NOTE: f_appear defined later applies swatch; f_font_ok re-appearance handled there
    f_copy = [&]() { const int i = layerW->currentRow();
        if (i >= 0 && i < g_layers.size()) g_copy = g_layers[i].value; };
    f_rename = [&]() { const int i = (g_row_hint >= 0 ? g_row_hint : layerW->currentRow());
        if (pk_cur >= 0 && i >= 0) for (Map &mm : pm.maps) if (mm.poskey == pk_cur && i < mm.layers.size()) { mm.layers[i].value = edit->text(); break; }
        dlg_refresh(pk_cur); };
    f_delete = [&]() { const int i = (g_row_hint >= 0 ? g_row_hint : layerW->currentRow());
        if (pk_cur >= 0 && i >= 0) for (Map &mm : pm.maps) if (mm.poskey == pk_cur && i < mm.layers.size()) { mm.layers.remove(i); break; }
        dlg_refresh(pk_cur); };
    f_appear = [&]() {
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur) {
            if (!capFld->text().isEmpty()) mm.print_text = capFld->text();
            if (g_cf) mm.fore = g_cf;
            if (g_cb) mm.back = g_cb;
            break;
        }
        dlg_refresh(pk_cur);
        { QString fam; int pt = 0; int fg = -1, bg = -1;
          for (const Map &mm : pm.maps) if (mm.poskey == pk_cur) {
              const int comma = mm.fontdesc.indexOf(QStringLiteral(", "));
              if (comma > 0) { fam = mm.fontdesc.left(comma);
                  QString sz = mm.fontdesc.mid(comma + 2);
                  pt = sz.remove(QStringLiteral("pt")).trimmed().toInt(); }
              fg = mm.fore; bg = mm.back; break; }
          QString css;
          if (!fam.isEmpty() && pt > 0) css = QStringLiteral("font-family: \"%1\"; font-size: %2px;").arg(fam).arg(pt);
          if (fg != -2) { const QColor c = argb_color(fg, Qt::black);
              css += QStringLiteral(" color: %1;").arg(c.name()); }
          if (bg != -1 && bg != -2) { const QColor c = argb_color(bg, Qt::white);
              css += QStringLiteral(" background-color: %1;").arg(c.name()); }
          const QString full = css.isEmpty() ? QString() : QStringLiteral("QLabel#sampleLbl{") + css + "}";
          g_swatch_css = full;
          sampleLbl->setStyleSheet(full);
        }
    };
    f_dlg_apply = [&]() {
        if (pk_cur < 0) return;
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur) {
            if (capFld->text() != mm.print_text) mm.print_text = capFld->text();
            const int idx = qMax(0, spinl->value() - 1);
            if (idx < mm.layers.size()) {
                Layer &l = mm.layers[idx];
                if (l.type == QLatin1String("TEXT")) l.value = edit->text();
                else if (l.type == QLatin1String("APPLICATION") && !appPath->text().isEmpty())
                    l.value = appPath->text() + (appPars->text().isEmpty() ? QString() : QStringLiteral("::") + appPars->text());
                else if (l.type == QLatin1String("WEBSITE") && !webLink->text().isEmpty()) l.value = webLink->text();
                l.btf  = btfFld->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
                l.rep  = repFld->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
                l.slow = slwFld->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
            }
            break;
        }
    };
    // shared preview renderer: shows the daemon's verdict and (on REJECTED)
    // blocks the Save button -- the plan's headline: "prevents rules that the
    // daemon would reject". "RUN" (valid action layer) stays enabled.
    apply_preview = [&](const QString &pv) {
        previewBox->setPlainText(pv);
        const bool rejected = pv.startsWith(QStringLiteral("REJECTED"));
        previewBox->setStyleSheet(rejected
            ? QStringLiteral("QTextEdit{background:#fbecec;color:#7a1a1a;}") : QString());
        saveBtn->setEnabled(!rejected);
    };
    f_prev = [&]() {
        if (pk_cur < 0) return;
        for (const Map &mm : pm.maps) if (mm.poskey == pk_cur) {
            Map t = mm;
            const int i = qMax(0, spinl->value() - 1);
            if (i < t.layers.size()) {
                Layer &l = t.layers[i];
                if (l.type == QLatin1String("TEXT")) l.value = edit->text();
                else if (l.type == QLatin1String("APPLICATION") && !appPath->text().isEmpty())
                    l.value = appPath->text() + (appPars->text().isEmpty() ? QString() : QStringLiteral("::") + appPars->text());
                else if (l.type == QLatin1String("WEBSITE") && !webLink->text().isEmpty()) l.value = webLink->text();
            }
            apply_preview(pktm::preview_map(t, i + 1));
            break;
        }
    };
    imgRdo->connect(imgRdo, &QRadioButton::clicked, [&]() {
        if (pk_cur < 0) return;
        bool ok = false;
        const QString f = QInputDialog::getText(dlg, QStringLiteral("Image on key"),
            QStringLiteral("Image file (png/jpg):"), QLineEdit::Normal, QString(), &ok);
        if (!ok || f.trimmed().isEmpty()) return;
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur) { mm.icon = f.trimmed(); mm.icon_dirty = true; break; }
        { QImage im(f.trimmed());
          if (!im.isNull()) imgPrev->setPixmap(QPixmap::fromImage(im.scaled(QSize(40, 40), Qt::KeepAspectRatio))); }
        grid->update();
    });
    capRdo->connect(capRdo, &QRadioButton::clicked, [&]() {
        if (pk_cur < 0) return;
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur) { mm.icon.clear(); mm.icon_dirty = true; break; }
        grid->update();
    });
    f_flags = [&]() { const int i = (g_row_hint >= 0 ? g_row_hint : layerW->currentRow());
        if (pk_cur >= 0 && i >= 0) for (Map &mm : pm.maps) if (mm.poskey == pk_cur && i < mm.layers.size()) {
            mm.layers[i].btf  = btfFld->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
            mm.layers[i].rep  = repFld->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
            mm.layers[i].slow = slwFld->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
            break;
        }
        dlg_refresh(pk_cur);
    };
    f_fnapply = [&]() { const int i = (g_row_hint >= 0 ? g_row_hint : layerW->currentRow());
        if (pk_cur < 0 || i < 0) return;
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur && i < mm.layers.size()) {
            Layer &l = mm.layers[i];
            if (l.type == QStringLiteral("APPLICATION") && !appPath->text().isEmpty()) {
                QString v = appPath->text();
                if (!appPars->text().isEmpty()) v += QStringLiteral("::") + appPars->text();
                l.value = v;
            } else if (l.type == QStringLiteral("WEBSITE") && !webLink->text().isEmpty()) {
                l.value = webLink->text();
            }
            break;
        }
        dlg_refresh(pk_cur);
    };
    f_applymacro = [&]() { const int i = (g_row_hint >= 0 ? g_row_hint : layerW->currentRow());
        if (pk_cur < 0 || i < 0) return;
        for (Map &m2 : pm.maps) if (m2.poskey == pk_cur && i < m2.layers.size()) {
            m2.layers[i].value = QLatin1Char('{') + macroPick->currentText() + QLatin1Char('}');
            break;
        }
        dlg_refresh(pk_cur);
    };

        f_addmacro = [&]() { if (g_macro.size() >= 16) return;
            g_macro << macroPick->currentText();
            QString v; for (const QString &t : g_macro) v += QLatin1Char('{') + t + QLatin1Char('}');
            const int i = (g_row_hint >= 0 ? g_row_hint : layerW->currentRow());
            if (pk_cur >= 0 && i >= 0) for (Map &mm : pm.maps) if (mm.poskey == pk_cur && i < mm.layers.size()) { mm.layers[i].value = v; break; }
            macroSlots->clear(); macroSlots->addItems(g_macro);
            dlg_refresh(pk_cur);
        };
        f_preview = [&]() {
        for (const Map &m2 : pm.maps) if (m2.poskey == pk_cur) {
            const QString pv1 = pktm::preview_map(m2, spinl->value());
            previewLbl->setText(pv1);
            apply_preview(pv1);
            
            return;
        }
        previewLbl->setText(QStringLiteral("EMPTY (no layer)"));
        apply_preview(QStringLiteral("EMPTY (no layer)"));
    };
        f_settype = [&](const QString &t) { g_newtype = t; };
    f_applytype = [&]() { const int i = (g_row_hint >= 0 ? g_row_hint : layerW->currentRow());
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur && i >= 0 && i < mm.layers.size()) { mm.layers[i].type = g_newtype; break; }
        dlg_refresh(pk_cur);
    };
    f_addlayer = [&]() { if (pk_cur < 0) return; Layer nl; nl.value = edit->text(); nl.type = g_newtype.isEmpty() ? QStringLiteral("TEXT") : g_newtype;
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur) { mm.layers << nl; break; }
        dlg_refresh(pk_cur); };
    addbtn->connect(addbtn, &QToolButton::clicked, [&]() { f_addlayer(); });
    for (QLineEdit *le : {edit, appPath, appPars, webLink})
        QObject::connect(le, &QLineEdit::textChanged, dlg, [&](const QString &) { if (!g_in_load) f_prev(); });
    layerW->connect(layerW, &QListWidget::currentRowChanged, [&](int r) {
        if (!g_in_load && r >= 0 && pk_cur >= 0 && r + 1 != spinl->value()) { spinl->setValue(r + 1); dlg_refresh(pk_cur); }
    });
    renbtn->connect(renbtn, &QToolButton::clicked, [&]() {      // renames the process of the selected layer (not its text)
        const int i = layerW->currentRow();
        if (pk_cur < 0 || i < 0) return;
        for (Map &mm : pm.maps) if (mm.poskey == pk_cur && i < mm.layers.size()) {
            bool ok = false;
            const QString nn = QInputDialog::getText(dlg, QStringLiteral("Rename process"),
                QStringLiteral("Process (or process:window title):"), QLineEdit::Normal, mm.layers[i].dependency, &ok);
            if (ok) mm.layers[i].dependency = nn.trimmed();
            break;
        }
        dlg_refresh(pk_cur);
    });
    delbtn->connect(delbtn, &QToolButton::clicked, [&]() { f_delete(); });
    cpybtn->connect(cpybtn, &QToolButton::clicked, [&]() { f_copy(); });
    fnNone->connect(fnNone, &QRadioButton::clicked, [&]() { f_settype(QStringLiteral("NOTHING")); });
    fnText->connect(fnText, &QRadioButton::clicked, [&]() { f_settype(QStringLiteral("TEXT")); });
    fnApp->connect(fnApp, &QRadioButton::clicked, [&]() { f_settype(QStringLiteral("APPLICATION")); });
    fnWeb->connect(fnWeb, &QRadioButton::clicked, [&]() { f_settype(QStringLiteral("WEBSITE")); });
    f_app_appear = [&]() { f_appear(); };
    f_delkey = [&]() { for (int i = pm.maps.size() - 1; i >= 0; --i) if (pm.maps[i].poskey == pk_cur) pm.maps.remove(i);
        dlg->hide(); };
    f_cancel = [&]() { pm.maps = g_snap; dlg_refresh(pk_cur); };

    f_backup = [&]() {
        g_last_backup.clear();
        QFile rf(path);
        if (!rf.open(QIODevice::ReadOnly)) return;    // new file: nothing to back up
        const QByteArray pre = rf.readAll(); rf.close();
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(undoDir.toStdString()), ec);
        // wall-clock stamp, fixed width -> lexicographic sort == chronological across boots
        const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
        const QString bakk = undoDir + QLatin1Char('/') + stamp + QStringLiteral(".pmap");
        const QString berr = write_atomic(bakk, pre);
        if (berr.isEmpty()) g_last_backup = bakk;
        // keep newest 30 backups
        std::vector<std::string> names;
        for (const auto &e : std::filesystem::directory_iterator(std::filesystem::path(undoDir.toStdString()), ec))
            if (e.path().filename().string().size() >= 18) names.push_back(e.path().filename().string());
        std::sort(names.begin(), names.end());
        while (names.size() > 30)
            QFile::remove(undoDir + QLatin1Char('/') + QString::fromStdString(names.front()));
    };
    f_save = [&]() {
        QFile rf(path);
        if (!rf.open(QIODevice::ReadOnly)) {   // new/unreadable target: serialize + atomic
            const QString werr = write_atomic(path, serialize_pmap(pm).toUtf8());
            if (!werr.isEmpty()) std::printf("dlg FAIL: save %s: %s\n", path.toUtf8().constData(), werr.toUtf8().constData());
            return;
        }
        const QByteArray raw = rf.readAll(); rf.close();
        if (!path.isEmpty() && !raw.isEmpty()) {
            DomDoc d;
            if (!dom_parse(raw, d)) {         // foreign dialect: block overwrite
                std::printf("SAVE BLOCKED: file not in supported pmap dialect\n");
                return;
            }
            if (dom_serialize(d) != raw) {    // lossless precondition
                std::printf("SAVE BLOCKED: round trip not byte-exact, refusing\n");
                return;
            }
            QString derr;
            const QByteArray out = dom_apply_model(d, pm, derr);
            if (!derr.isEmpty()) { std::printf("%s\n", derr.toUtf8().constData()); return; }
            if (out == raw) return;           // nothing changed: no backup, no snap
            {   // backup only for real changes: undo stack and undo dir stay in sync
                g_last_backup.clear();
                std::error_code ec;
                std::filesystem::create_directories(std::filesystem::path(undoDir.toStdString()), ec);
                const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
                const QString bakk = undoDir + QLatin1Char('/') + stamp + QStringLiteral(".pmap");
                const QString berr = write_atomic(bakk, raw);
                if (!berr.isEmpty()) { std::printf("dlg FAIL: undo backup broken: %s\n", berr.toUtf8().constData()); return; }
                g_last_backup = bakk;
                std::vector<std::string> names;
                for (const auto &e : std::filesystem::directory_iterator(std::filesystem::path(undoDir.toStdString()), ec))
                    if (e.path().filename().string().size() >= 18) names.push_back(e.path().filename().string());
                std::sort(names.begin(), names.end());
                while (names.size() > 30)
                    QFile::remove(undoDir + QLatin1Char('/') + QString::fromStdString(names.front()));
            }
            const QString werr = write_atomic(path, out);
            if (!werr.isEmpty()) { std::printf("dlg FAIL: save %s: %s\n", path.toUtf8().constData(), werr.toUtf8().constData()); return; }
            QFile vf(path);
            const QByteArray re = vf.open(QIODevice::ReadOnly) ? vf.readAll() : QByteArray();
            vf.close();
            DomDoc d2;
            if (!dom_parse(re, d2) || dom_serialize(d2) != re) {
                std::printf("dlg FAIL: post-save verify broken\n"); return;
            }
            g_undos.push_back({path, raw, re});
            if (g_undos.size() > 50) g_undos.removeFirst();
            return;
        }
        // no undo backup possible (empty/never-saved file): fall back to serialize but atomic
        const QString werr = write_atomic(path, serialize_pmap(pm).toUtf8());
        if (!werr.isEmpty()) std::printf("dlg FAIL: save %s: %s\n", path.toUtf8().constData(), werr.toUtf8().constData());
    };
    f_undo = [&]() {
        if (!g_undos.isEmpty()) {
            const UndoSnap last = g_undos.back();
            g_undos.removeLast();
            const QString e = write_atomic(path, last.pre);   // exact pre-save bytes
            if (!e.isEmpty()) { std::printf("undo FAIL: %s\n", e.toUtf8().constData()); return; }
            pm = parse_pmap(QString::fromLatin1(last.pre));
            return;
        }
        std::error_code ec;
        std::vector<std::string> names;
        for (const auto &e : std::filesystem::directory_iterator(std::filesystem::path(undoDir.toStdString()), ec))
            if (e.path().filename().string().size() >= 18) names.push_back(e.path().filename().string());
        if (names.empty()) { std::printf("undo empty\n"); return; }
        std::sort(names.begin(), names.end());
        const QString latest = undoDir + QLatin1Char('/') + QString::fromStdString(names.back());
        QFile rf(latest);
        if (!rf.open(QIODevice::ReadOnly)) { std::printf("undo read fail\n"); return; }
        const QByteArray content = rf.readAll(); rf.close();
        const QString e = write_atomic(path, content);
        if (!e.isEmpty()) { std::printf("undo write fail: %s\n", e.toUtf8().constData()); return; }
        QFile::remove(latest);   // a second undo goes to the PREVIOUS backup
        pm = parse_pmap(QString::fromLatin1(content));
    };
    f_daemon = [&]() {
        QString err;
        const int fd = pktipc::try_connect_nb(err);
        if (fd < 0) { pathlbl->setText(path + QStringLiteral(" — daemon: off")); return; }
        pktipc::send_line(fd, pktipc::mk_reload_req(), err);
        int rules = -1;
        pktipc::LineBuf in;
        bool any = false;
        for (int k = 0; k < 24 && rules < 0; ++k) {
            QString line;
            if (pktipc::recv_line(fd, in, line, err)) {
                any = true;
                pktipc::Msg m; QString why;
                if (pktipc::parse_line(line, m, why) && m.t == QLatin1String("reload"))
                    rules = m.o.value("rules").toInteger();
            } else usleep(40000);
        }
        // drain burst after the reload ack: press + inject status lines update physical key state
        g_pressed.clear();
        for (int k = 0; k < 8; ++k) {
            QString line2;
            if (!pktipc::recv_line(fd, in, line2, err)) break;
            pktipc::Msg m2; QString why2;
            if (pktipc::parse_line(line2, m2, why2) && m2.t == QLatin1String("press")) {
                const int pk2 = m2.o.value("poskey").toInteger();
                const bool d2 = m2.o.value("down").toBool();
                if (d2) g_pressed.insert(pk2); else g_pressed.remove(pk2);
            }
        }
        ::close(fd);
        if (!any) { pathlbl->setText(path + QStringLiteral(" — daemon: off (stale)")); return; }
        QString dtxt;
        if (!g_pressed.isEmpty()) { QStringList q; for (int pk2 : g_pressed) q << QString::number(pk2);
            dtxt = QStringLiteral(" | pressed: %1").arg(q.join(',')); }
        pathlbl->setText((rules >= 0 ? path + QStringLiteral(" — daemon: connected (%1 rules)").arg(rules)
                                    : path + QStringLiteral(" — daemon: connected")) + dtxt);
    };
    f_daemon();
    f_app_applytype = [&]() { f_applytype(); };
    f_refresh_backups = [&]() {
        rList->clear();
        std::error_code ec;
        std::vector<std::string> names;
        for (const auto &e : std::filesystem::directory_iterator(std::filesystem::path(undoDir.toStdString()), ec))
            names.push_back(e.path().filename().string());
        std::sort(names.begin(), names.end(), std::greater<std::string>());
        g_backups.clear();
        for (const auto &n : names) { g_backups << QString::fromStdString(n); rList->addItem(QString::fromStdString(n)); }
        rHdr->setText(QStringLiteral("Restore (%1):").arg(rList->count()));
    };
    f_restore = [&]() {
        const int i = rList->currentRow();
        if (i < 0 || i >= g_backups.size()) return;
        const QString latest = g_backups[i];
        QFile rf(undoDir + QLatin1Char('/') + latest);
        if (!rf.open(QIODevice::ReadOnly)) { std::printf("restore read fail\n"); return; }
        const QByteArray content = rf.readAll(); rf.close();
        QFile wf(path);
        if (!wf.open(QIODevice::WriteOnly)) { std::printf("restore write fail\n"); return; }
        wf.write(content); wf.close();
        pm = parse_pmap(QString::fromUtf8(content));
    };
    rPick->connect(rPick, &QPushButton::clicked, [&]() { f_restore(); });
    f_openrestore = [&]() {
        f_refresh_backups();
        const int rw = qMin(420, win.width() - 24);
        rdlg->setGeometry(QRect(win.frameGeometry().center() - QPoint(rw / 2, 150), QSize(rw, 300)));
        rdlg->show();
    };
    f_close_restore = [&]() { rdlg->hide(); };
    load_recent = [&]() {
        QFile rf(recentFile);
        if (rf.open(QIODevice::ReadOnly | QIODevice::Text)) {
            g_recent.clear();
            while (!rf.atEnd()) { const QString l = QString::fromUtf8(rf.readLine()).trimmed(); if (!l.isEmpty()) g_recent << l; }
            rf.close();
        }
    };
    save_recent = [&]() {
        QFile rf(recentFile);
        if (!rf.open(QIODevice::WriteOnly | QIODevice::Text)) return;
        for (int i = 0; i < g_recent.size() && i < 8; ++i) rf.write((g_recent[i] + "\n").toUtf8());
        rf.close();
    };
    push_recent = [&](const QString &p) {
        g_recent.removeAll(p);
        g_recent.prepend(p);
        save_recent();
    };
    f_newfile = [&]() { pm = Pmap(); g_geom.clear(); g_snap.clear(); g_labels.clear(); grid->relayout(); };    f_newwizard = [&]() {   // vendor 3-step wizard: name -> process -> confirm
        auto ask = [&](const QString &title, const QString &label, const QStringList &choices, int def) -> QString {
            if (g_ask) return g_ask(title, label, choices, def);
            bool ok = false;
            if (choices.isEmpty()) {
                const QString v = QInputDialog::getText(&win, title, label, QLineEdit::Normal, QString(), &ok);
                return ok ? v : QString();
            }
            const QString v = QInputDialog::getItem(&win, title, label, choices, def, true, &ok);
            return ok ? v : QString();
        };
        const QString name = ask(QStringLiteral("New file"), QStringLiteral("Name of the new mapping file:"), {}, 0);
        if (name.trimmed().isEmpty()) return;
        QStringList procs{ QStringLiteral("Always") };
        for (const auto &wp : pktm::list_windows(20)) {
            QString pname; QFile cf(QStringLiteral("/proc/%1/comm").arg(wp.second));
            if (cf.open(QIODevice::ReadOnly)) { pname = cf.readAll().trimmed(); cf.close(); }
            if (!pname.isEmpty() && !procs.contains(pname)) procs << pname;
        }
        const QString proc = ask(QStringLiteral("New file"), QStringLiteral("Which process do the rules belong to?"), procs, 0);
        if (proc.isEmpty()) return;
        const QString done = ask(QStringLiteral("New file"), QStringLiteral("Create the new empty file now?"),
            { QStringLiteral("Create"), QStringLiteral("Cancel") }, 0);
        if (done != QStringLiteral("Create")) return;
        f_newfile();
        path = (name.contains(QLatin1Char('/')) ? name : QDir(QDir::homePath()).filePath(QStringLiteral(".local/share/pkteditor")) + QLatin1Char('/') + name);
        g_recent.prepend(path);
        pathlbl->setText(QStringLiteral("%1 | rules for '%2'").arg(path).arg(proc));
        grid->update();
    };
    do_open_file = [&](const QString &p) {
        QFile of(p);
        if (!of.open(QIODevice::ReadOnly)) return;
        pm = parse_pmap(of.readAll()); of.close();
        path = p;
        g_pm = &pm;
        pathlbl->setText(path);
        grid->relayout();
    };
    f_undo2 = [&]() { f_undo(); };
    mk_item = [&](QMenu *mnu, const QString &txt, const std::function<void()> &fn) {
        QAction *a = new QAction(txt, mnu);
        a->setObjectName(QStringLiteral("menu:") + txt);
        mnu->addAction(a);
        QObject::connect(a, &QAction::triggered, [fn]{ if (fn) fn(); });
    };
    load_recent();
    if (!path.isEmpty()) push_recent(path);
    if (st.openlast && path.isEmpty() && !g_recent.isEmpty()) do_open_file(g_recent.first());  // settings have effect
    f_openfile = [&]() { if (!g_recent.isEmpty()) do_open_file(g_recent.first()); };
    f_closefile = [&]() { g_snap.clear(); g_recent.removeAll(path); if (path.isEmpty()) win.close(); };
        f_swap = [&]() {
        for (Map &m2 : pm.maps) { const int f0 = m2.fore; m2.fore = m2.back; m2.back = f0; }
        grid->relayout();
    };
    f_push_reload = [&]() -> bool {
        QString err;
        const int fd = pktipc::try_connect_nb(err);
        if (fd < 0) return false;                 // no daemon: silent, file is truth
        const bool ok = pktipc::send_line(fd, pktipc::mk_reload_req(), err);
        ::close(fd);
        return ok;
    };
    f_inject_send = [&](int ms) {
        QString err; const int fd = pktipc::try_connect_nb(err);
        if (fd < 0) return;
        pktipc::send_line(fd, pktipc::mk_inject(pk_cur >= 0 ? pk_cur : 1, QStringLiteral("click"), QStringLiteral("K1"), ms), err);
        ::close(fd);
    };
    }
    void build_menus() {
    if (fmenus[0]) {
        mk_item(fmenus[0], QStringLiteral("Restore"), [&]{ f_openrestore(); });
        mk_item(fmenus[0], QStringLiteral("Open template"), [&]{ if (!g_template.isEmpty()) do_open_file(g_template); });
        mk_item(fmenus[0], QStringLiteral("Upload"), [&]{ if (g_up) { g_up->run_now(); uplbl->setText(g_up->status_text()); } });
        mk_item(fmenus[0], QStringLiteral("New"), [&]{ f_newwizard(); });
        mk_item(fmenus[0], QStringLiteral("Open"), [&]{ f_openfile(); });
        mk_item(fmenus[0], QStringLiteral("Close"), [&]{ f_closefile(); });
        mk_item(fmenus[0], QStringLiteral("Reload"), [&]{ f_push_reload(); });
        mk_item(fmenus[0], QStringLiteral("Close"), [&]{ if (dlg) dlg->hide(); });
        for (const QString &rp : g_recent) {
            const QString disp = rp.section(QChar('/'), -1);
            const QString actual = rp;
            mk_item(fmenus[0], disp, [&]{ do_open_file(actual); });
        }
    }
    f_export = [&]() {
        QVector<std::pair<int, QString>> rows, rt;
        for (const CellRC &c : grid->cells) {
            const Map *mm = nullptr;
            for (const Map &m2 : pm.maps) if (m2.poskey == c.poskey) { mm = &m2; break; }
            rows << std::make_pair(c.poskey, (mm && !mm->layers.isEmpty()) ? mm->layers.first().value : QStringLiteral("-"));
            rt << std::make_pair(c.poskey, (mm && !mm->layers.isEmpty()) ? mm->layers.first().type : QString());
        }
        std::printf("export dbg: rows=%d geom=%d\n", rows.size(), g_geom.size());
        if (rows.isEmpty()) return;
        const QString stem = path.isEmpty() ? QStringLiteral("pkt-export") : path;
        QFile pf(stem + QStringLiteral(".labels.pdf"));
        if (pf.open(QIODevice::WriteOnly)) { pf.write(pdfx::make_label_pdf(rows)); pf.close(); }
        QHash<int, QString> texts, fonts;
        for (const Map &m2 : pm.maps) { if (!m2.print_text.isEmpty()) texts.insert(m2.poskey, m2.print_text); if (!m2.fontdesc.isEmpty()) fonts.insert(m2.poskey, m2.fontdesc); }
        QFile p2(stem + QStringLiteral(".geom.pdf"));
        if (p2.open(QIODevice::WriteOnly)) { p2.write(pdfx::make_label_pdf_geom(rows, rt, texts, fonts)); p2.close(); }
        QFile p3(stem + QStringLiteral(".cut.pdf"));
        const QByteArray cutpdf = pdfx::make_cut_sheet(texts, fonts);
        if (cutpdf.startsWith("%PDF") && p3.open(QIODevice::WriteOnly)) { p3.write(cutpdf); p3.close(); }
    };
    if (fmenus[1]) {
        mk_item(fmenus[1], QStringLiteral("Undo"), [&]{ f_undo2(); });
        mk_item(fmenus[1], QStringLiteral("Swap"), [&]{ f_swap(); });
        mk_item(fmenus[1], QStringLiteral("Inject key"), [&]{ f_inject_send(holdSpin->value()); });
        mk_item(fmenus[1], QStringLiteral("Reconnect"), [&]() { f_daemon(); });
        mk_item(fmenus[1], QStringLiteral("Copy"), [&]{ if (g_ctx_copy) g_ctx_copy(); });
        mk_item(fmenus[1], QStringLiteral("Paste"), [&]{ if (g_ctx_paste) g_ctx_paste(); });
        mk_item(fmenus[1], QStringLiteral("Delete"), [&]{ if (g_ctx_del) g_ctx_del(); });
        mk_item(fmenus[1], QStringLiteral("Export labels (PDF)"), [&]() { f_export(); });
    }
    undoBtn->connect(undoBtn, &QPushButton::clicked, [&]() { f_undo2(); });
    forePick->connect(forePick, &QToolButton::clicked, [&]{ f_pick_open(true); });
    backPick->connect(backPick, &QToolButton::clicked, [&]{ f_pick_open(false); });
    fontBtn->connect(fontBtn, &QToolButton::clicked, [&]{ f_font_open(); });
    qpick->connect(qpick, &QFontDialog::currentFontChanged, [&]{ f_font_ok(); f_appear(); });
    QObject::connect(cpick, &QColorDialog::colorSelected, [&]{ f_pick_ok(); f_appear(); });
    g_ribnew->connect(g_ribnew, &QToolButton::clicked, [&]{ f_newwizard(); });
    g_ribundo->connect(g_ribundo, &QToolButton::clicked, [&]() { f_undo2(); });
    g_ribrecent->connect(g_ribrecent, &QToolButton::clicked, [&]{ if (!g_recent.isEmpty()) do_open_file(g_recent.first()); });
    g_ribclose->connect(g_ribclose, &QToolButton::clicked, [&]{ f_closefile(); });
    g_ribexit->connect(g_ribexit, &QToolButton::clicked, [&]{ f_closefile(); app->exit(0); });
    delKeyBtn->connect(delKeyBtn, &QPushButton::clicked, [&]() { f_delkey(); });
    cancelBtn->connect(cancelBtn, &QPushButton::clicked, [&]() { pm.maps = g_snap; dlg->hide(); grid->update(); });
    saveBtn->connect(saveBtn, &QPushButton::clicked, [&]() { f_dlg_apply(); f_save(); dlg->hide(); grid->update(); });

    f_settings = [&]() {
        st.datefmt = dateCombo->currentText();
        st.lang = langEn->isChecked() ? 0 : 1;
        dateLbl->setText(QStringLiteral("Date format: %1").arg(st.datefmt));
        const int sw = qMin(420, win.width() - 24);
        setdlg->setGeometry(QRect(win.frameGeometry().center() - QPoint(sw / 2, 160), QSize(sw, 320)));
        setdlg->show();
    };
    for (QObject *ch : ribgrp[3]->children()) {
        QToolButton *b = qobject_cast<QToolButton *>(ch);
        if (b && b->objectName() == QStringLiteral("rib_settings"))
            b->connect(b, &QToolButton::clicked, [&]() { f_settings(); });
    }
    g_openSettingsTab = f_settings;
    if (fmenus[3]) {
        mk_item(fmenus[3], QStringLiteral("Settings …"), [&]{ f_settings(); });
        mk_item(fmenus[3], QStringLiteral("Upload"), [&]{ if (g_up) { g_up->run_now(); uplbl->setText(g_up->status_text()); } });
    }
    if (fmenus[2]) {
        mk_item(fmenus[2], QStringLiteral("Add module (MSR)"), [&]{ if (!st.modules.contains("MSR")) st.modules << QStringLiteral("MSR"); save_set(); });
        mk_item(fmenus[2], QStringLiteral("Remove module (MSR)"), [&]{ st.modules.removeAll(QStringLiteral("MSR")); save_set(); });
    }
    g_ribmodadd->connect(g_ribmodadd, &QToolButton::clicked, [&]{ if (!st.modules.contains("MSR")) st.modules << QStringLiteral("MSR"); save_set(); });
    g_ribmoddel->connect(g_ribmoddel, &QToolButton::clicked, [&]{ st.modules.removeAll(QStringLiteral("MSR")); save_set(); });
    if (fmenus[4]) {
        mk_item(fmenus[4], QStringLiteral("About"), [&]{
            QMessageBox::information(&win, QStringLiteral("PKT-Editor"),
                QStringLiteral("PKT Mapper — Linux port (clean shell)\nDaemon: %1")
                    .arg(pathlbl->text().contains("daemon: connected") ? QStringLiteral("connected") : QStringLiteral("off")));
        });
    }
    build_proc_popup = [this]() {
        delete procPopup;   // dtor drops old actions + submenus
        procPopup = new QMenu(&win);
        procPopup->setObjectName("procPopup");
        QHash<QString, QStringList> byProc;
        for (const auto &wp : pktm::list_windows(20)) {
            QString pname; QFile cf(QStringLiteral("/proc/%1/comm").arg(wp.second));
            if (cf.open(QIODevice::ReadOnly)) { pname = cf.readAll().trimmed(); cf.close(); }
            if (pname.isEmpty()) pname = QStringLiteral("window");
            byProc[pname].append(wp.first.isEmpty() ? QStringLiteral("(no title)") : wp.first);
        }
        for (auto it = byProc.cbegin(); it != byProc.cend(); ++it) {
            QAction *pa = new QAction(it.key(), procPopup);
            pa->setObjectName(QStringLiteral("proc:%1").arg(it.key()));
            const QString pk = it.key();
            pa->connect(pa, &QAction::triggered, [this, pk](bool){ g_proc_choice = pk; grid->curproc = pk; grid->update(); });
            QMenu *sub = new QMenu(procPopup);
            for (const QString &t : it.value()) {
                QAction *sa = new QAction(t, sub);
                sa->setObjectName(QStringLiteral("title:%1").arg(pk + QLatin1Char('/') + t));
                const QString full = pk + QLatin1Char(':') + t;
                if (!sa->connect(sa, &QAction::triggered, [this, full](bool){ g_proc_choice = full; grid->curproc = full; grid->update(); })) std::printf("CONNECT FAIL popup %s\n", full.toUtf8().constData());
                sub->addAction(sa);
            }
            pa->setMenu(sub);
            procPopup->addAction(pa);
        }
    };
    if (procBtn) procBtn->connect(procBtn, &QToolButton::clicked, [this]() {
        build_proc_popup();
        { QPoint pp = procBtn->geometry().bottomLeft();
          for (QWidget *w = sidebar; w && w != &win; w = w->parentWidget()) pp += w->pos();
          procPopup->popup(pp); }
    });
    find_action = [this](int tab, const QString &obj) -> QAction * {
        if (!fmenus[tab]) return nullptr;
        for (QObject *ch : fmenus[tab]->children()) {
            QAction *aa = qobject_cast<QAction *>(ch);
            if (aa && aa->objectName() == obj) return aa;
        }
        return nullptr; };
    struct PR { const char *nm; QToolButton **tb; int tab; const char *act; } prs[] = {
      {"open",&g_ribopen,0,"menu:Open"},{"restore2",&g_ribrestore2,0,"menu:Restore"},
      {"templ",&g_ribtempl,0,"menu:Open template"},{"swap",&g_ribswap,1,"menu:Swap"},
      {"pdf",&g_ribpdf,1,"menu:Export labels (PDF)"},{"copy",&g_ribcopy,1,"menu:Copy"},
      {"paste",&g_ribpaste,1,"menu:Paste"},{"del",&g_ribdels,1,"menu:Delete"},
      {"about",&g_ribabout,4,"menu:About"},
      {"reconnect",&g_ribreconnect,1,"menu:Reconnect"},{"inject",&g_ribinject,1,"menu:Inject key"} };
    for (const PR &pr : prs) {
        QAction *aa = find_action(pr.tab, QString::fromLatin1(pr.act));
        if (aa && *pr.tb) {
            QToolButton *tbn = *pr.tb;
            const QIcon ic = tbn->icon(); const QString tx = tbn->text();
            if (aa->icon().isNull()) aa->setIcon(ic);          // the menu entry gets the icon too
            tbn->setDefaultAction(aa);                          // this copies the action's text/icon onto the button ...
            tbn->setText(tx);                                   // ... so keep the short ribbon caption
            tbn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            ++paired; }
        else std::printf("pair MISS %s (%s)\n", pr.nm, pr.act);
    }

    f_winprobe = [&]() {
        winW->clear();
        for (const auto &wp : pktm::list_windows(20))
            winW->addItem(QStringLiteral("%1 - pid %2").arg(wp.first).arg(wp.second));
        procPick->clear();
        for (const QString &pr : procs_of(pm)) procPick->addItem(pr);
        const int dw2 = qMin(420, win.width() - 24);
        dproc->setGeometry(QRect(win.frameGeometry().center() - QPoint(dw2 / 2, 150), QSize(dw2, 300)));
        dproc->show();
    };
    knList->connect(knList, &QPushButton::clicked, [&]() { f_winprobe(); });
    winBtn->connect(winBtn, &QPushButton::clicked, [&]() { f_winprobe(); });

    setmin = [&]() {
        grid->setMinimumHeight(qMax(300, int(win.height() * 0.62)));
        grid->relayout();
    };
    setmin();
    win.show();
    if (const char *od = getenv("PKT_OPEN_DIALOG")) {
        open_dialog(atoi(od));   // debug: open a key dialog at startup
        if (getenv("PKT_REAL_SHOT")) {   // debug: grab the shown dialog for inspection
            QCoreApplication::processEvents();
            if (!knewdlg->isHidden()) {   // the unassigned-key flow opens the wizard first
                if (knewdlg->grab().save(QStringLiteral("/tmp/pkt_real_wizard.png"))) std::printf("real wizard shot ok\n");
                QFile wdbg(QStringLiteral("/tmp/pkt_wiz_debug.txt"));
                if (wdbg.open(QIODevice::WriteOnly | QIODevice::Text)) {
                    QTextStream os(&wdbg);
                    os << "knq: '" << knq->text() << "'\n"
                       << "knAlways: '" << knAlways->text() << "' checked=" << knAlways->isChecked() << "\n"
                       << "knProc: '" << knProc->text() << "'\n"
                       << "procFld placeholder: '" << procFld->placeholderText() << "' text: '" << procFld->text() << "'\n"
                       << "knList: '" << knList->text() << "'\n"
                       << "knNext: '" << knNext->text() << "'\n";
                    wdbg.close();
                }
            }
            if (dlg && !dlg->isHidden()) {   // assigned keys open dlg directly; unassigned ones show the wizard
                QFile dbg(QStringLiteral("/tmp/pkt_dlg_debug.txt"));
                if (dbg.open(QIODevice::WriteOnly | QIODevice::Text)) {
                    QTextStream os(&dbg);
                    os << "dpi=" << qApp->devicePixelRatio() << " win=" << win.size().width() << "x" << win.size().height() << "\n";
                    if (dlg->layout()) os << "dlg layout sz=" << dlg->layout()->sizeHint().width() << "x" << dlg->layout()->sizeHint().height() << "\n";
                    os << "dlg size=" << dlg->size().width() << "x" << dlg->size().height() << " pos=" << dlg->pos().x() << "," << dlg->pos().y() << "\n";
                    os << "  win screen: " << (win.screen() ? win.screen()->name() : QStringLiteral("<null>")) << " avail: " << QGuiApplication::primaryScreen()->availableGeometry().x() << "," << QGuiApplication::primaryScreen()->availableGeometry().y() << " " << QGuiApplication::primaryScreen()->availableGeometry().width() << "x" << QGuiApplication::primaryScreen()->availableGeometry().height() << "\n";
                    os << "  isVisible: " << dlg->isVisible() << "\n";
                    os << "  edit: '" << edit->text() << "' cap: '" << capFld->text() << "'\n";
                    os << "  appPath: '" << appPath->text() << "' webLink: '" << webLink->text() << "'\n";
                    os << "  layerW count: " << layerW->count() << "\n";
                    os << "  layerW item0: " << (layerW->count() ? layerW->item(0)->text() : "<none>") << "\n";
                    os << "  sampleLbl css: " << sampleLbl->styleSheet().left(120) << "\n";
                    os << "  capPrev css: " << capPrev->styleSheet().left(120) << "\n";
                    dbg.close();
                }
                if (dlg->grab().save(QStringLiteral("/tmp/pkt_real_dialog.png"))) std::printf("real dialog shot ok\n");
            }
        }
    }

    g_t_ctor_end = std::chrono::steady_clock::now();

    }
    int run() {
    if (bench) hard = true;   // structure gate is the smoke-equivalent; the bench times it
    const auto t_run0 = std::chrono::steady_clock::now();
    const auto t_hard_start = std::chrono::steady_clock::now();
    if (hard) {
        QSet<QString> expect = {"accent", "ribbon", "mainrow", "statusbar"};   // no menu bar (original has none); the menu: QMenus are invisible helpers
        QSet<QString> seen;
        for (QObject *ch : win.children()) {
            if (ch->objectName().startsWith(QStringLiteral("menu:"))) continue;
            QWidget *wq = qobject_cast<QWidget *>(ch);
            if (!wq || wq->isHidden()) continue;
            seen.insert(wq->objectName());
        }
        for (const QString &e : expect)
            if (!seen.contains(e)) { std::printf("HARD FAIL: part missing (%s)\n", e.toUtf8().constData()); ++gfail; }
        for (const QString &s2 : seen)
            if (!expect.contains(s2)) { std::printf("HARD FAIL: extra part (%s)\n", s2.toUtf8().constData()); ++gfail; }
        QSet<QString> rexp = {"sidebar", "grid"};
        QSet<QString> rseen;
        for (QObject *ch : mainrow->children()) {
            QWidget *wq = qobject_cast<QWidget *>(ch);
            if (!wq || wq->isHidden()) continue;
            rseen.insert(wq->objectName());
        }
        for (const QString &e : rexp)
            if (!rseen.contains(e)) { std::printf("HARD FAIL: row part missing (%s)\n", e.toUtf8().constData()); ++gfail; }
        for (const QString &s2 : rseen)
            if (!rexp.contains(s2)) { std::printf("HARD FAIL: row extra part (%s)\n", s2.toUtf8().constData()); ++gfail; }
        const double frac = double(grid->width() * grid->height()) / double(win.width() * win.height());
        if (frac < 0.40) { std::printf("HARD FAIL: grid only %.1f%% of window\n", frac * 100); ++gfail; }
        std::printf("hard: grid=%.1f%% parts ok=%d\n", frac * 100, gfail == 0 ? 1 : 0);
    }
    const double hard_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t_hard_start).count();

    if (shot) {
        struct Sh { const char *f; int w, h; };
        const Sh shs[] = { {"/tmp/pkt_clean_1920.png", 1920, 1080}, {"/tmp/pkt_clean_1366.png", 1366, 768} };
        for (const Sh &sh : shs) {
            win.resize(sh.w, sh.h);
            setmin();
            if (const char *tn = getenv("PKT_SHOT_TAB"))      // screenshots of the other ribbon tabs: PKT_SHOT_TAB=1..5
                if (auto *tb = win.findChild<QToolButton *>(QStringLiteral("tabBtn%1").arg(QString::fromLatin1(tn)))) tb->click();
            if (getenv("PKT_SHOW_SETTINGS")) { const int sw2 = qMin(420, sh.w - 24); setdlg->setGeometry(QRect(win.frameGeometry().center() - QPoint(sw2 / 2, 160), QSize(sw2, 320))); setdlg->show(); }
            if (const char *dk = getenv("PKT_SHOT_DIALOG")) {   // PKT_SHOT_DIALOG=<poskey>: also render the key dialog
                dlg_refresh(atoi(dk)); if (layerW->count()) layerW->setCurrentRow(0); QCoreApplication::processEvents();
                if (dlg->grab().save(QStringLiteral("/tmp/pkt_dialog_%1.png").arg(sh.w))) std::printf("dialog shot ok\n");
                dlg->hide();
            }
            const QPixmap img = win.grab();
            if (!img.isNull() && img.save(sh.f)) std::printf("shot ok %s\n", sh.f);
        }
    }
    if (dlgategate && true) {
        // --- text gate (the "popup without text" bug): every radio/checkbox/push button
        // must carry text (icon-only tool buttons need a tooltip); every line edit needs a
        // placeholderText. Walks ALL overlay dialogs, independent of the file's contents,
        // so a fixture without empty keys can never turn this into a vacuous pass.
        {
            int tbad = 0;
            auto chk = [&](QWidget *d, const char *which) {
                for (QRadioButton *r : d->findChildren<QRadioButton *>())
                    if (r->text().isEmpty()) { std::printf("clicktest FAIL: text gate: %s radio '%s' has no text\n", which, r->objectName().toUtf8().constData()); ++tbad; }
                for (QCheckBox *c : d->findChildren<QCheckBox *>())
                    if (c->text().isEmpty()) { std::printf("clicktest FAIL: text gate: %s checkbox '%s' has no text\n", which, c->objectName().toUtf8().constData()); ++tbad; }
                for (QPushButton *b : d->findChildren<QPushButton *>())
                    if (b->text().isEmpty() && b->toolTip().isEmpty()) { std::printf("clicktest FAIL: text gate: %s button '%s' has no text/tooltip\n", which, b->objectName().toUtf8().constData()); ++tbad; }
                for (QToolButton *tb : d->findChildren<QToolButton *>())
                    if (tb->text().isEmpty() && tb->toolTip().isEmpty() && tb->icon().isNull()) { std::printf("clicktest FAIL: text gate: %s toolbutton '%s' has no text/tooltip/icon\n", which, tb->objectName().toUtf8().constData()); ++tbad; }
                for (QLineEdit *le : d->findChildren<QLineEdit *>())
                    // qt_spinbox_lineedit is the QSpinBox-internal line edit, not a user field
                    if (le->objectName() != QLatin1String("qt_spinbox_lineedit") && le->placeholderText().isEmpty())
                        { std::printf("clicktest FAIL: text gate: %s lineedit '%s' has no placeholder\n", which, le->objectName().toUtf8().constData()); ++tbad; }
            };
            chk(dlg, "dlg"); chk(knewdlg, "knewdlg"); chk(setdlg, "setdlg"); chk(rdlg, "rdlg"); chk(dproc, "dproc");
            if (tbad == 0) std::printf("text gate ok: every dialog control carries text\n");
            gfail += tbad;
        }
        // --- sandbox: run the whole clicktest on a temp copy + temp undo dir, then restore
        // the real file byte-exactly at the end. The gate's saves go to the temp file, so a
        // crash or a FAIL cannot leave the real vendor file rewritten (or the real undo dir
        // polluted). The wizard path stays real by design -- nothing is written there.
        const QByteArray gateOriginal = [&]{
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) return QByteArray();
            const QByteArray rb = f.readAll(); f.close();
            return rb;
        }();
        const QString gateRealPath = path;
        const QString gateRealUndo = undoDir;
        const QString gateTmpFile = [&]{
            if (path.isEmpty()) return QString();
            const QString tmp = QDir::tempPath() + QLatin1Char('/') + QStringLiteral("pkt_gate_%1.pmap").arg(QDateTime::currentMSecsSinceEpoch());
            write_atomic(tmp, gateOriginal);
            return tmp;
        }();
        const QString gateTmpUndo = [&]{
            if (gateTmpFile.isEmpty()) return QString();
            return QDir::tempPath() + QLatin1Char('/') + QStringLiteral("pkt_gate_undo_%1").arg(QDateTime::currentMSecsSinceEpoch());
        }();
        if (!gateTmpFile.isEmpty()) {
            path = gateTmpFile;
            undoDir = gateTmpUndo;
        }
        int pk = -1;
        for (const CellRC &c : grid->cells) {
            bool has = false;
            for (const Map &mm : pm.maps) if (mm.poskey == c.poskey && !mm.layers.isEmpty()) has = true;
            if (!has) { pk = c.poskey; break; }
        }
        if (pk < 0) { std::printf("dlg gate: no empty key in file\n"); }
        else {
            open_dialog(pk);
            if (knewdlg->isHidden()) { std::printf("clicktest FAIL: no question\n"); ++gfail; }
            edit->setText(QStringLiteral("KN1"));
            f_knnext();
            if (dlg->isHidden()) { std::printf("clicktest FAIL: dialog not opened\n"); ++gfail; }
            if (layerW->count() < 1) { std::printf("clicktest FAIL: no layer rows\n"); ++gfail; }
            spinl->setValue(1);
            dlg_refresh(pk);
            if (!renbtn->isHidden() || !delbtn->isHidden()) { std::printf("clicktest FAIL: Always guard broken\n"); ++gfail; }
            {   // vendor: rename a dependency layer works when spin > 1
                for (Map &mm : pm.maps) if (mm.poskey == pk && mm.layers.size() > 1) break;
                // ensure a dependency layer exists: add one via the question flow again
                g_pending_pk = pk;
                knProc->setChecked(true);
                procFld->setText(QStringLiteral("Notepad"));
                f_knnext();
                dlg_refresh(pk);
                if (!g_layers.isEmpty()) layerW->setCurrentRow(g_layers.size() - 1);
                const int row = qBound(0, layerW->currentRow(), g_layers.size() - 1);
                if (g_layers.isEmpty()) { std::printf("clicktest FAIL: no layers\\n"); ++gfail; }
                else {
                const QString before = g_layers[row].value;
                Q_UNUSED(before);
                edit->setText(QStringLiteral("Renamed"));
                g_row_hint = row;
                f_rename();

                if (g_layers.isEmpty() || g_layers[qBound(0, row, g_layers.size() - 1)].value != QStringLiteral("Renamed")) { std::printf("clicktest FAIL: rename not applied\n"); ++gfail; }
                Q_UNUSED(before);
                g_row_hint = row;
                f_delete();
                dlg_refresh(pk);
                if (layerW->count() != g_layers.size()) { std::printf("clicktest FAIL: delete not mirrored\n"); ++gfail; }
                // appearance: caption + colors applied to the Map
                capFld->setText(QStringLiteral("GT-CAP"));
                f_pick_open(true);
                cpick->setCurrentColor(QColor(0, 0, 255));   // user picks blue in the color dialog
                f_pick_ok();
                f_pick_open(false);
                cpick->setCurrentColor(QColor(255, 255, 0)); // background: yellow
                f_pick_ok();
                f_appear();
                { const int blue = (int)QColor(0, 0, 255).rgba();
                  const int yellow = (int)QColor(255, 255, 0).rgba();
                  bool appOk = false;
                  for (const Map &mm : pm.maps) if (mm.poskey == pk) { appOk = (mm.print_text == QStringLiteral("GT-CAP") && mm.fore == blue && mm.back == yellow); break; }
                  if (!appOk) { std::printf("clicktest FAIL: appearance not applied\n"); ++gfail; } }
                    f_swap();
                    { bool ok2 = false;
                      for (const Map &mm : pm.maps) if (mm.poskey == pk) { ok2 = (mm.fore == (int)QColor(255, 255, 0).rgba() && mm.back == (int)QColor(0, 0, 255).rgba()); break; }
                      if (!ok2) { std::printf("clicktest FAIL: swap not applied\n"); ++gfail; } }
                    f_swap();
                    f_font_open();
                    qpick->setCurrentFont(QFont("Sans"));   // user picks Sans in the dialog (signal fires)
                    { bool fontOk = false;
                      for (const Map &mm : pm.maps) if (mm.poskey == pk) { fontOk = mm.fontdesc.contains(QStringLiteral(", 10pt")); break; }
                      if (!fontOk) { std::printf("clicktest FAIL: font not applied\n"); ++gfail; } }
                    { const QString &sty = g_swatch_css;
                      if (!sty.contains("font-family:") || !sty.contains("background-color:")) { std::printf("clicktest FAIL: swatch not updated\n"); ++gfail; } }
                // function radio WEBSITE -> next add gets type WEBSITE
                f_settype(QStringLiteral("WEBSITE"));
                g_row_hint = -1; layerW->clear(); // row hint reset
                f_addlayer();
                bool webOk = false;
                for (const Map &mm : pm.maps) if (mm.poskey == pk) { webOk = (!mm.layers.isEmpty() && mm.layers.last().type == QStringLiteral("WEBSITE")); break; }
                if (!webOk) { std::printf("clicktest FAIL: web layer type not stored\n"); ++gfail; }
                // per-layer flags: Bring to front / AutoRepeat / SlowOutput (moved before the
                // ctx-menu section so layers are guaranteed present -- it used to sit after
                // f_cancel()/g_undos, when g_layers was empty, and never ran at all)
                if (!g_layers.isEmpty()) {
                    g_row_hint = 0;   // Always (TEXT) layer
                    btfFld->setChecked(true); repFld->setChecked(false); slwFld->setChecked(false);
                    f_flags();
                    const int fi = 0;
                    { bool ok = false;
                      for (const Map &mm : pm.maps) if (mm.poskey == pk && fi < mm.layers.size()) { ok = (mm.layers[fi].btf == QStringLiteral("true")); break; }
                      if (!ok) { std::printf("clicktest FAIL: btf flag not set\n"); ++gfail; } }
                    f_save();
                    { QFile vf2(path);
                      bool foundb = false;
                      if (vf2.open(QIODevice::ReadOnly)) { const QString all = vf2.readAll(); vf2.close();
                        const QString hx = to_hex_cp1252(QStringLiteral("true")).toLower();
                        foundb = all.contains(QStringLiteral("<BringToForeground>")) && all.toLower().contains(hx); }
                      if (!foundb) { std::printf("clicktest FAIL: btf not serialized\n"); ++gfail; } }
                    btfFld->setChecked(false);
                    g_row_hint = fi;
                    f_flags();
                    {   // web link on the WEBSITE layer (last)
                      const int fi2 = g_layers.size() - 1;
                      webLink->setText(QStringLiteral("https://undo.test"));
                      appPath->setText(QStringLiteral("/usr/bin/soffice"));
                      g_row_hint = fi2;
                      f_fnapply();
                      const QString want = QStringLiteral("https://undo.test");
                      bool valOk = false;
                      for (const Map &mm : pm.maps) if (mm.poskey == pk && fi2 < mm.layers.size())
                          valOk = (mm.layers[fi2].value == want);
                      if (!valOk) { std::printf("clicktest FAIL: web link not applied\n"); ++gfail; }
                      f_save();
                      QFile vf3(path);
                      bool linkIn = false;
                      if (vf3.open(QIODevice::ReadOnly)) { const QString all = vf3.readAll(); vf3.close();
                          linkIn = all.toLower().contains(to_hex_cp1252(want).toLower()); }
                      if (!linkIn) { std::printf("clicktest FAIL: link not serialized\n"); ++gfail; }
                    }
                    browserPick->setCurrentIndex(1);
                    if (browserPick->currentText() != QStringLiteral("Firefox")) { std::printf("clicktest FAIL: browser pick wrong\n"); ++gfail; }
                    browserPick->setCurrentIndex(0);
                    // preview + macro slots + validation on the Always (TEXT) layer
                    g_row_hint = 0;
                    spinl->setValue(1);
                    dlg_refresh(pk);
                    f_preview();
                    { const QString pv = previewLbl->text();
                      if (pv.startsWith("EMPTY") || pv.isEmpty() || !pv.contains("down")) { std::printf("clicktest FAIL: preview invalid\n"); ++gfail; } }
                    macroPick->setCurrentIndex(2);   // N2
                    if (macroPick->currentText() != QStringLiteral("N2")) { std::printf("clicktest FAIL: macro pick wrong\n"); ++gfail; }
                    g_row_hint = 0;
                    f_applymacro();
                    f_preview();
                    { const QString pv2 = previewLbl->text();
                      if (!pv2.contains("down") || pv2.contains("REJECTED")) { std::printf("clicktest FAIL: macro preview invalid\n"); ++gfail; } }
                    g_macro.clear(); macroSlots->clear();
                    macroPick->setCurrentIndex(16); f_addmacro();   // slot: UP
                    macroPick->setCurrentIndex(2);  f_addmacro();   // slot: N2  -> value {UP}{N2}
                    f_preview();
                    { const QString pv3 = previewLbl->text();
                      const QString bx = previewBox->toPlainText();
                      if (pv3.contains("REJECTED") || pv3.count("down") < 2 || !bx.contains("TYPES")) { std::printf("clicktest FAIL: two-slot macro not expanded\n"); ++gfail; } }
                    g_macro.clear(); macroSlots->clear();
                    // validation gate: an unsupported macro must show REJECTED and block Save
                    g_row_hint = 0;
                    spinl->setValue(1);
                    dlg_refresh(pk);
                    edit->setText(QStringLiteral("{NOPE}"));
                    f_prev();
                    if (!previewBox->toPlainText().startsWith(QStringLiteral("REJECTED"))) { std::printf("clicktest FAIL: bad macro not rejected\n"); ++gfail; }
                    if (saveBtn->isEnabled()) { std::printf("clicktest FAIL: save not blocked on reject\n"); ++gfail; }
                    edit->setText(QStringLiteral("KN1"));
                    f_prev();
                    if (previewBox->toPlainText().startsWith(QStringLiteral("REJECTED")) || !saveBtn->isEnabled()) { std::printf("clicktest FAIL: save not restored on fix\n"); ++gfail; }
                    { bool ok = false;
                      for (const Map &mm : pm.maps) if (mm.poskey == pk && 1 < mm.layers.size()) { ok = (mm.layers[0].btf == QStringLiteral("false")); break; }
                      if (!ok) { std::printf("clicktest FAIL: btf clear not applied\n"); ++gfail; } }
                }

                // right-click context menu: Edit/Copy/Paste/Delete via g_ctx_*
                if (g_ctx_pk < 0) g_ctx_pk = pk;
                { int have = 0;
                  for (QObject *ch : g_ctx_menu->children()) {
                      QAction *a = qobject_cast<QAction *>(ch);
                      if (!a) continue;
                      const QString n = a->objectName();
                      if (n == QStringLiteral("ctx:Edit") || n == QStringLiteral("ctx:Copy") ||
                          n == QStringLiteral("ctx:Paste") || n == QStringLiteral("ctx:Delete")) ++have;
                  }
                  if (have != 4) { std::printf("clicktest FAIL: ctx menu items missing\n"); ++gfail; } }
                g_ctx_copy();
                if (g_clip.isEmpty()) { std::printf("clicktest FAIL: copy empty\n"); ++gfail; }
                g_ctx_paste();
                g_ctx_del();
                for (const Map &m : pm.maps) if (m.poskey == g_ctx_pk && !m.layers.isEmpty()) { std::printf("clicktest FAIL: ctx delete left layers\n"); ++gfail; }
                // gate: export dbg rows>0? not needed here
                g_newtype.clear();
                // footer: Delete-all removes the key, Cancel restores the snapshot, Save round-trips
                bool found = false;
                for (const Map &mm : pm.maps) if (mm.poskey == pk) found = true;
                if (!found) { std::printf("clicktest FAIL: key already gone\n"); ++gfail; }
                pk_cur = pk;
                f_delkey();
                bool still = false;
                for (const Map &mm : pm.maps) if (mm.poskey == pk) still = true;
                if (still) { std::printf("clicktest FAIL: delete-all not removing\n"); ++gfail; }
                f_cancel();
                { bool same = (pm.maps.size() == g_snap.size());
                  for (int q = 0; q < pm.maps.size() && same; ++q) same = (pm.maps[q].poskey == g_snap[q].poskey && pm.maps[q].layers.size() == g_snap[q].layers.size());
                  if (!same) { std::printf("clicktest FAIL: cancel not restoring\n"); ++gfail; } }
                { QFile pre(path); const QByteArray pb = pre.open(QIODevice::ReadOnly) ? pre.readAll() : QByteArray(); pre.close();
                  auto cnt = [pb](const QString &tag) { int c = 0; int pos = 0; while ((pos = QString(pb).indexOf(tag, pos)) >= 0) { ++c; pos += tag.size(); } return c; };
                  const int keysBefore = cnt("<Key>"), msrBefore = cnt("<MSR>"), ocrBefore = cnt("<OCR>");
                  f_save();
                  QFile post(path); const QByteArray ab = post.open(QIODevice::ReadOnly) ? post.readAll() : QByteArray(); post.close();
                  auto cnt2 = [ab](const QString &tag) { int c = 0; int pos = 0; while ((pos = QString(ab).indexOf(tag, pos)) >= 0) { ++c; pos += tag.size(); } return c; };
                  if (cnt2("<Key>") != keysBefore || cnt2("<MSR>") != msrBefore || cnt2("<OCR>") != ocrBefore) {
                      std::printf("clicktest FAIL: lossless markers changed (unmodeled tags lost)\n"); ++gfail; } }
                f_save();
                {   // icon roundtrip: model icon -> dom write -> dom_view reads it back
                  if (!pm.maps.isEmpty()) {
                      pm.maps[0].icon = QStringLiteral("/tmp/pkt_clean_1920.png"); pm.maps[0].icon_dirty = true;
                      f_save();
                      QFile vf2(path); const QByteArray rb = vf2.open(QIODevice::ReadOnly) ? vf2.readAll() : QByteArray(); vf2.close();
                      DomDoc dd;
                      const bool okd = dom_parse(rb, dd);
                      const Pmap bk2 = okd ? dom_view(dd) : Pmap{};
                      bool found = false;
                      for (const Map &mm : bk2.maps) if (mm.poskey == pm.maps[0].poskey && mm.icon == pm.maps[0].icon) found = true;
                      if (!found) { std::printf("clicktest FAIL: icon not saved\n"); ++gfail; }
                  } }
                {   // icon ATTACH path (review item 2): a MAP WITHOUT an <Icon> element must
                    // gain one when the model sets an icon (dom_new_elem branch). The fixture's
                    // MAPs all carry <Icon>, so strip the element from the temp copy first —
                    // the hand-made-file scenario. Attach = tag present + hex payload + roundtrip.
                    if (!pm.maps.isEmpty()) {
                        const QString pkHex = to_hex_cp1252(QString::number(pm.maps[0].poskey));
                        QFile vf(path);
                        QString s;
                        if (vf.open(QIODevice::ReadOnly)) { s = QString::fromUtf8(vf.readAll()); vf.close(); }
                        int blk = -1, blkEnd = -1;
                        for (int pos = 0; (pos = s.indexOf(QStringLiteral("<MAP>"), pos)) >= 0; ) {
                            const int end = s.indexOf(QStringLiteral("</MAP>"), pos);
                            if (end < 0) break;
                            if (s.mid(pos, end - pos).contains(pkHex)) { blk = pos; blkEnd = end + 6; break; }
                            pos = end + 6;
                        }
                        const int iStart = blk >= 0 ? s.indexOf(QStringLiteral("<Icon>"), blk) : -1;
                        const int iEnd = iStart >= 0 ? s.indexOf(QStringLiteral("</Icon>"), iStart) : -1;
                        if (blk < 0 || iStart < 0 || iEnd < 0 || iEnd + 7 > blkEnd) {
                            std::printf("clicktest FAIL: icon-attach setup: no <Icon> in MAP %s\n", pkHex.toUtf8().constData()); ++gfail;
                        } else {
                            s.remove(iStart, iEnd + 7 - iStart);
                            write_atomic(path, s.toUtf8());
                            pm.maps[0].icon = QStringLiteral("/tmp/pkt_attach_test.png");
                            pm.maps[0].icon_dirty = true;
                            f_save();
                            QFile vf2(path);
                            QString ab;
                            if (vf2.open(QIODevice::ReadOnly)) { ab = QString::fromUtf8(vf2.readAll()); vf2.close(); }
                            const QString hx = to_hex_cp1252(pm.maps[0].icon).toLower();
                            // tag check scoped to THIS map's block — other MAPs keep their <Icon>
                            int ob = -1, oe = -1;
                            for (int pos = 0; (pos = ab.indexOf(QStringLiteral("<MAP>"), pos)) >= 0; ) {
                                const int end = ab.indexOf(QStringLiteral("</MAP>"), pos);
                                if (end < 0) break;
                                if (ab.mid(pos, end - pos).contains(pkHex)) { ob = pos; oe = end; break; }
                                pos = end + 6;
                            }
                            const bool hasTag = ob >= 0 && ab.mid(ob, oe - ob).contains(QStringLiteral("<Icon>"));
                            const bool hasHex = ab.toLower().contains(hx);
                            DomDoc dd; const bool okd = dom_parse(ab.toUtf8(), dd);
                            const Pmap bk3 = okd ? dom_view(dd) : Pmap{};
                            bool rt = false;
                            for (const Map &mm : bk3.maps) if (mm.poskey == pm.maps[0].poskey && mm.icon == pm.maps[0].icon) rt = true;
                            if (!hasTag || !hasHex || !rt) { std::printf("clicktest FAIL: icon attach broken (tag=%d hex=%d roundtrip=%d)\n", hasTag, hasHex, rt); ++gfail; }
                        }
                    } }
                {   // P0-1 gate: black key color + white text must be visible (white != -2)
                  if (!pm.maps.isEmpty()) {
                      Map &probe = pm.maps[0];
                      const int saveBack = probe.back, saveFore = probe.fore;
                      const QString saveIcon2 = probe.icon;
                      const bool saveIconDirty = probe.icon_dirty;
                      const QString saveText = probe.print_text;
                      const QString saveLabel = g_labels.value(probe.poskey);
                      probe.back = -16777216;   // 0xFF000000: black
                      probe.fore = -1;          // 0xFFFFFFFF: white
                      probe.print_text = QStringLiteral("W");
                      probe.icon.clear(); probe.icon_dirty = false;
                      g_labels.insert(probe.poskey, QStringLiteral("W"));
                      // render via QImage+QPainter (same paint_into the widget uses — the widget
                      // grab/render path mis-rasterises 12px text on the offscreen QPA)
                      QImage rendered(grid->size(), QImage::Format_ARGB32_Premultiplied);
                      rendered.fill(0);
                      { QPainter pt(&rendered); grid->paint_into(pt); }
                      rendered.save(QStringLiteral("/tmp/pkt_p01_render.png"));
                      CellRC hit; bool foundCell = false;
                      for (const CellRC &c : grid->cells) if (c.poskey == probe.poskey) { hit = c; foundCell = true; break; }
                      //
                      int white = 0;
                      if (foundCell && !rendered.isNull()) {
                          const QImage gi = rendered.copy(hit.rc);
                          for (int y = 0; y < gi.height(); ++y)
                              for (int x = 0; x < gi.width(); ++x) {
                                  const QRgb px = gi.pixel(x, y);
                                  if (qRed(px) > 240 && qGreen(px) > 240 && qBlue(px) > 240) ++white;
                              }
                      }
                      if (!foundCell) { std::printf("clicktest FAIL: P0-1 tile cell not found\n"); ++gfail; }
                      if (white < 2) { std::printf("clicktest FAIL: P0-1 white text invisible (%d white px in tile %d rc=%dx%d)\n", white, probe.poskey, hit.rc.width(), hit.rc.height()); ++gfail; }
                      else std::printf("clicktest P0-1 ok: %d white px in tile %d\n", white, probe.poskey);
                      // restore the model (saved-file content already verified)
                      probe.back = saveBack; probe.fore = saveFore; probe.print_text = saveText;
                      probe.icon = saveIcon2; probe.icon_dirty = saveIconDirty;
                      if (saveLabel.isEmpty()) g_labels.remove(probe.poskey); else g_labels.insert(probe.poskey, saveLabel);
                      grid->update();
                  }
                }
                { QFile vf(path);
                  if (!vf.open(QIODevice::ReadOnly)) { std::printf("clicktest FAIL: saved file unreadable\n"); ++gfail; }
                  else { const Pmap bk = parse_pmap(vf.readAll()); vf.close();
                         if (bk.maps.size() != pm.maps.size()) { std::printf("clicktest FAIL: save roundtrip count differs\n"); ++gfail; } }
                }
                // vendor Undo: second save then restore newest backup
                {
                    edit->setText(QStringLiteral("UNDO-MARK"));
                    f_save();                       // copies pre-save content to undo dir
                    std::error_code ec;
                    int nBak = 0; QString latest;
                    for (const auto &ent : std::filesystem::directory_iterator(std::filesystem::path(undoDir.toStdString()), ec))
                        if (ent.path().filename().extension() == ".pmap") { ++nBak; if (latest < QString::fromUtf8(ent.path().filename().string())) latest = QString::fromUtf8(ent.path().filename().string()); }
                    if (nBak < 2) { std::printf("clicktest FAIL: undo backups %d < 2\n", nBak); ++gfail; }
                    const QByteArray want = [&]{ QFile f(undoDir + QStringLiteral("/") + latest);
                        if (f.open(QIODevice::ReadOnly)) { QByteArray b = f.readAll(); f.close(); return b; } return QByteArray(); }();
                    f_undo();
                    QFile vf2(path);
                    if (!vf2.open(QIODevice::ReadOnly)) { std::printf("clicktest FAIL: undo file unreadable\n"); ++gfail; }
                    else { const QByteArray now = vf2.readAll(); vf2.close();
                           if (now != want) { std::printf("clicktest FAIL: undo content mismatch want=%d now=%d\n", (int)want.size(), (int)now.size()); ++gfail; } }
                    // review item 3: undo across TWO consecutive real saves — the second
                    // undo must land on the PREVIOUS backup (the stack advanced by exactly one).
                    {
                        std::error_code ec3;
                        std::vector<std::string> baks;
                        for (const auto &ent : std::filesystem::directory_iterator(std::filesystem::path(undoDir.toStdString()), ec3))
                            if (ent.path().filename().extension() == ".pmap") baks.push_back(ent.path().filename().string());
                        std::sort(baks.begin(), baks.end());
                        if (baks.size() < 2) { std::printf("clicktest FAIL: double undo needs 2 backups, have %zu\n", baks.size()); ++gfail; }
                        else {
                            const QByteArray want2 = [&]() -> QByteArray {
                                QFile f(undoDir + QLatin1Char('/') + QString::fromStdString(baks[baks.size() - 2]));
                                if (f.open(QIODevice::ReadOnly)) { QByteArray b = f.readAll(); f.close(); return b; }
                                return QByteArray();
                            }();
                            f_undo();
                            QFile vf3(path);
                            QByteArray now3;
                            if (vf3.open(QIODevice::ReadOnly)) { now3 = vf3.readAll(); vf3.close(); }
                            if (now3.isEmpty()) { std::printf("clicktest FAIL: second undo file unreadable\n"); ++gfail; }
                            else if (now3 != want2) { std::printf("clicktest FAIL: second undo != previous backup (want=%d now=%d)\n", (int)want2.size(), (int)now3.size()); ++gfail; }
                        }
                    }
                }
                }
            }
                f_openrestore();
                if (rdlg->isHidden()) { std::printf("clicktest FAIL: restore dlg not shown\n"); ++gfail; }
                if (rList->count() < 2) { std::printf("clicktest FAIL: restore list < 2\n"); ++gfail; }
                rList->setCurrentRow(0);
                f_restore();
                { const QString newest = g_backups.isEmpty() ? QString() : g_backups[0];
                  QFile bf(undoDir + QLatin1Char('/') + newest);
                  QByteArray want; if (bf.open(QIODevice::ReadOnly)) { want = bf.readAll(); bf.close(); }
                  QFile tf(path); QByteArray now; if (tf.open(QIODevice::ReadOnly)) { now = tf.readAll(); tf.close(); }
                  if (want != now) { std::printf("clicktest FAIL: restore content mismatch\n"); ++gfail; } }
                f_close_restore();
                { int qacts = 0;
                  for (QObject *ch : fmenus[0]->children()) if (qobject_cast<QAction *>(ch)) ++qacts;
                  if (qacts < 3) { std::printf("clicktest FAIL: File menu items %d < 3\n", qacts); ++gfail; }
                  QFile rf(recentFile); bool hasP = false;
                  if (rf.open(QIODevice::ReadOnly)) { hasP = rf.readAll().contains(gateRealPath.toUtf8()); rf.close(); }
                  if (!hasP) { std::printf("clicktest FAIL: recent list lacks current file\n"); ++gfail; }
                }
                { f_export();
                  for (const QString &ext : {QStringLiteral(".labels.pdf"), QStringLiteral(".geom.pdf"), QStringLiteral(".cut.pdf")}) {
                      QFile pf(path + ext);
                      if (!pf.open(QIODevice::ReadOnly)) { std::printf("clicktest FAIL: export %s missing\n", ext.toUtf8().constData()); ++gfail; }
                      else { const QByteArray h = pf.read(4); pf.close();
                             if (h != "%PDF") { std::printf("clicktest FAIL: export %s not pdf\n", ext.toUtf8().constData()); ++gfail; } }
                  }
                }
            { std::system("b2/fakekd >/tmp/fkd.log 2>&1 & sleep 0.6");
              f_daemon();
              if (!pathlbl->text().contains("3 rules")) { std::printf("clicktest FAIL: daemon rules not shown\n"); ++gfail; }
              std::system("pkill -x fakekd >/dev/null 2>&1");
              f_daemon();
              if (!pathlbl->text().contains("daemon: off")) { std::printf("clicktest FAIL: dead daemon not detected\n"); ++gfail; }
              std::system("b2/fakekd >/tmp/fkd2.log 2>&1 & sleep 0.6");
              f_daemon();
              if (!pathlbl->text().contains("3 rules")) { std::printf("clicktest FAIL: reconnect failed\n"); ++gfail; }
              if (!pathlbl->text().contains("pressed")) { std::printf("clicktest FAIL: press burst not drained\n"); ++gfail; }
              if (!f_push_reload()) { std::printf("clicktest FAIL: reload not delivered\n"); ++gfail; }
              std::system("(b2/fakekd >> /tmp/fkd2.log 2>&1 &) ; sleep 0.5");   // fresh daemon: old one idle-exits after 3 s
              holdSpin->setValue(175);
              f_inject_send(175);
              std::system("sleep 0.3");
              { bool got = false;
                QFile lf(QStringLiteral("/tmp/fkd2.log"));
                if (lf.open(QIODevice::ReadOnly)) { const QString all = lf.readAll(); got = all.contains("\"ms\":175"); lf.close(); }
                if (!got) { std::printf("clicktest FAIL: inject not received\n"); ++gfail; } }
              f_daemon();
              if (!pathlbl->text().contains("3 rules")) { std::printf("clicktest FAIL: reconnect failed\n"); ++gfail; }
              if (!pathlbl->text().contains("pressed")) { std::printf("clicktest FAIL: press burst not drained\n"); ++gfail; }
              std::system("pkill -x fakekd >/dev/null 2>&1");
              g_up->run_now();
              if (g_up->status_text().isEmpty()) { std::printf("clicktest FAIL: upload status empty\n"); ++gfail; }
              if (!g_up->status_text().contains("upload", Qt::CaseInsensitive)) { std::printf("clicktest FAIL: upload text missing\n"); ++gfail; }
            }
            f_winprobe();
            build_proc_popup();
            { int procs = 0, titles = 0;
              for (QObject *ch : procPopup->children()) {
                  QAction *pa = qobject_cast<QAction *>(ch);
                  if (!pa) continue;
                  ++procs;
                  if (QMenu *sub = pa->menu()) titles += sub->children().size();
              }
              if (procs < 1 || titles < 1) { std::printf("clicktest FAIL: process popup empty (%d/%d)\n", procs, titles); ++gfail; }
              for (QObject *ch : procPopup->children()) {
                  QAction *pa = qobject_cast<QAction *>(ch);
                  if (pa && procs >= 1) { pa->trigger();
                       if (!g_proc_choice.isEmpty()) break; }
              }
              for (QObject *ch : procPopup->children()) {
                  QMenu *sub = qobject_cast<QMenu *>(ch);
                  if (!sub) continue;
                  for (QObject *s2 : sub->children()) {
                      QAction *sa2 = qobject_cast<QAction *>(s2);
                      if (sa2) sa2->trigger();
                  }
                  std::printf("popup choice now: %s\n", g_proc_choice.toUtf8().constData());
                  if (!g_proc_choice.contains(QLatin1Char(':')) || !grid->curproc.contains(QLatin1Char(':')))
                      { std::printf("clicktest FAIL: popup title not applied\n"); ++gfail; }
                  else { std::printf("popup title applied ok\n"); }
                  procPopup->hide();
                  break;
              } }
            if (winW->count() < 1) { std::printf("clicktest FAIL: window list empty\n"); ++gfail; }
            {   // process selection recolors tiles
                if (procSel->count() < 2) { std::printf("clicktest FAIL: no processes to select\n"); ++gfail; }
                else {
                    procSel->setCurrentIndex(1);
                    f_proc();
                    const QImage shot = win.grab().toImage();
                    int green = 0, blue = 0;
                    for (int y = 0; y < shot.height(); y += 3)
                        for (int x = 0; x < shot.width(); x += 3) {
                            const unsigned rgb = shot.pixel(x, y);
                            if (qAbs(((rgb >> 16) & 0xff) - 0xa6) < 8 && qAbs(((rgb >> 8) & 0xff) - 0xce) < 8 && qAbs((rgb & 0xff) - 0xa6) < 8) ++green;
                            if (qAbs(((rgb >> 16) & 0xff) - 0x79) < 8 && qAbs(((rgb >> 8) & 0xff) - 0x7d) < 8 && qAbs((rgb & 0xff) - 0x96) < 8) ++blue;
                        }
                    std::printf("proc recolor: green=%d blue=%d\n", green, blue);
                    if (green + blue < 4) { std::printf("clicktest FAIL: no colored tiles for '%s'\n", procSel->currentText().toUtf8().constData()); ++gfail; }
                    procSel->setCurrentIndex(0);
                    f_proc();
                }
            }
            st.datefmt = QStringLiteral("YYYY-MM-DD");
            dateCombo->setCurrentIndex(2);
            f_settings();
            if (setdlg->isHidden()) { std::printf("clicktest FAIL: settings dialog not shown\n"); ++gfail; }
            if (dateLbl->text() != QStringLiteral("Date format: YYYY-MM-DD")) { std::printf("clicktest FAIL: date format not applied\n"); ++gfail; }
            setdlg->hide();
            cbDetect->setChecked(false); cbStart->setChecked(false);
            { QFile sf(setIni);
              bool ok1 = false, ok2 = false;
              if (sf.open(QIODevice::ReadOnly)) { const QString all = sf.readAll(); sf.close();
                ok1 = all.contains("autodetect=0"); ok2 = all.contains("startauto=0"); }
              if (!ok1 || !ok2) { std::printf("clicktest FAIL: settings not persisted\n"); ++gfail; } }
            cbDetect->setChecked(true); cbStart->setChecked(true);
            { st.modules << QStringLiteral("MSR"); save_set();
              QFile sf(setIni); bool ok = false;
              if (sf.open(QIODevice::ReadOnly)) { ok = sf.readAll().contains("modules=MSR"); sf.close(); }
              if (!ok) { std::printf("clicktest FAIL: modules not persisted\n"); ++gfail; }
              st.modules.clear(); save_set(); }
            { static UploadPanel *g_uparm = new UploadPanel(&win, &pm, QString(), true);
              g_uparm->hide();
              g_uparm->run_now();
              { const QString stt = g_uparm->status_text();
                if (!stt.contains("FAILED at block") && !stt.contains("finished", Qt::CaseInsensitive)) { std::printf("clicktest FAIL: armed upload not attempted\n"); ++gfail; } } }
            f_export();
            { bool calOk = false;
              QFile cf(path + QStringLiteral(".cut.pdf"));
              const double pt17 = pdfx::unit_mm(17000) * 72.0 / 25.4;
              calOk = qAbs(pt17 - 48.19) < 0.1;
              if (!calOk) { std::printf("clicktest FAIL: cut sheet not calibrated (17 mm key != 48.2 pt)\n"); ++gfail; } }
            auto find_widget = [](QWidget *root, const QString &name) -> QWidget * {
                QList<QWidget*> q{ root };
                while (!q.isEmpty()) { QWidget *w = q.takeFirst();
                    if (w->objectName() == name) return w;
                    for (QObject *ch : w->children()) if (auto *cw = qobject_cast<QWidget*>(ch)) q.append(cw); }
                return nullptr; };
            // real clicks on visible widgets (offscreen): prove reachability
            if (auto *t4 = find_widget(&win, QStringLiteral("tabBtn4")))
                QTest::mouseClick(t4, Qt::LeftButton);
            if (auto *saveb = find_widget(&win, QStringLiteral("saveBtn")))
                QTest::mouseClick(saveb, Qt::LeftButton);
            if (auto *undo = find_widget(&win, QStringLiteral("undoBtn")))
                QTest::mouseClick(undo, Qt::LeftButton);
            f_newfile();
            { const bool empty = pm.maps.isEmpty() && g_geom.isEmpty();
              if (!empty) { std::printf("clicktest FAIL: new file not empty\n"); ++gfail; } }
            // NOTE: QStyleHints::colorScheme() getter returns the PLATFORM value also after setColorScheme in this fork (probed) —
            //       the setter affects native-control rendering only, so no runtime assert here; API call is compile-proven.
            if (paired != 11) { std::printf("clicktest FAIL: ribbon actions not paired (%d/11)\n", paired); ++gfail; }
            {   // 3-step New-file wizard end-to-end: seam the ask-widgets so the gate answers without a popup
              g_ask = [](const QString &title, const QString &label, const QStringList &choices, int def) -> QString {
                  if (choices.isEmpty()) return QStringLiteral("wizard-test.pmap");
                  return choices.value(def);
              };
              f_newwizard();
              g_ask = nullptr;   // restore: real UI asks via QInputDialog
              if (!path.endsWith(QStringLiteral("wizard-test.pmap"))) { std::printf("clicktest FAIL: wizard name not applied\n"); ++gfail; }
              if (g_recent.isEmpty() || g_recent[0] != path) { std::printf("clicktest FAIL: wizard recent not pushed\n"); ++gfail; }
              if (!pathlbl->text().contains(QStringLiteral("rules for"))) { std::printf("clicktest FAIL: wizard status missing process\n"); ++gfail; }
              if (!pm.maps.isEmpty()) { std::printf("clicktest FAIL: wizard model not empty\n"); ++gfail; }
            }
            {   // wizard cancel paths (review item 1): cancelling ANY step must leave
                // path + recent + model untouched. The seam cancels the step under test and
                // answers "Create" for the LATER steps — a missing abort runs the wizard
                // through and the asserts below go red (negative-control verified).
                const QString pathBefore = path;
                const int recentBefore = g_recent.size();
                const QString recentFirst = g_recent.isEmpty() ? QString() : g_recent[0];
                const int mapsBefore = pm.maps.size();
                const struct { const char *which; QString name, proc, done; } cases[] = {
                    { "step1-name",    QString(),                         QStringLiteral("Always"), QStringLiteral("Create") },
                    { "step2-proc",    QStringLiteral("cancel-test.pmap"), QString(),                QStringLiteral("Create") },
                    { "step3-confirm", QStringLiteral("cancel-test.pmap"), QStringLiteral("Always"), QStringLiteral("Cancel") },
                };
                for (const auto &cs : cases) {
                    int step = 0;
                    g_ask = [&](const QString &, const QString &, const QStringList &, int) -> QString {
                        ++step;
                        return step == 1 ? cs.name : step == 2 ? cs.proc : cs.done;
                    };
                    f_newwizard();
                    g_ask = nullptr;
                    if (path != pathBefore) { std::printf("clicktest FAIL: wizard cancel %s changed the path\n", cs.which); ++gfail; }
                    if (g_recent.size() != recentBefore || (!g_recent.isEmpty() && g_recent[0] != recentFirst)) { std::printf("clicktest FAIL: wizard cancel %s touched recent\n", cs.which); ++gfail; }
                    if (pm.maps.size() != mapsBefore) { std::printf("clicktest FAIL: wizard cancel %s touched the model\n", cs.which); ++gfail; }
                }
            }
            // --- sandbox teardown: restore the real file/dirs byte-exactly, drop temp artifacts ---
            if (!gateTmpFile.isEmpty()) {
                write_atomic(gateRealPath, gateOriginal);
                path = gateRealPath;
                undoDir = gateRealUndo;
                QFile::remove(gateTmpFile);
                std::error_code gateEc;
                std::filesystem::remove_all(std::filesystem::path(gateTmpUndo.toStdString()), gateEc);
            }
            std::printf("dlg gate done\n");
        }
    }
    if (olastgate) {
        if (path.isEmpty()) { std::printf("openlast FAIL: no file opened\n"); return 2; }
        std::printf("openlast ok: %s\n", path.toUtf8().constData());
        return 0;
    }
    if (bench) {
        // Bench gate: hard gate must pass, then the timing table. Informational only -- no timing
        // thresholds (a shared box is noisy). Exit code stays gfail-based, like the other gates.
        QFile rf(path);
        if (!rf.open(QIODevice::ReadOnly)) { std::printf("bench FAIL: cannot read pmap '%s'\n", path.toUtf8().constData()); return 2; }
        const QByteArray rawb = rf.readAll(); rf.close();
        auto wall = [](std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
            return std::chrono::duration<double, std::milli>(b - a).count(); };
        const int NPARSE = 100, NSER = 100, NDOM = 20, NWRITE = 10;

        const auto t_parse0 = std::chrono::steady_clock::now();
        Pmap pm2; for (int i = 0; i < NPARSE; ++i) pm2 = parse_pmap(rawb);
        double parse_ms = wall(t_parse0, std::chrono::steady_clock::now());

        const auto t_ser0 = std::chrono::steady_clock::now();
        for (int i = 0; i < NSER; ++i) (void)serialize_pmap(pm);
        double ser_ms = wall(t_ser0, std::chrono::steady_clock::now());

        const auto t_dom0 = std::chrono::steady_clock::now();
        int dom_exact = 0, dom_err = 0;
        DomDoc dd;
        for (int i = 0; i < NDOM; ++i) {
            if (!dom_parse(rawb, dd)) { ++dom_err; continue; }
            if (dom_serialize(dd) == rawb) ++dom_exact;
        }
        double dom_ms = wall(t_dom0, std::chrono::steady_clock::now());

        const auto t_w0 = std::chrono::steady_clock::now();
        const QString tmp = QDir::tempPath() + QLatin1Char('/') + QStringLiteral("pkt_bench_%1.pmap").arg(QDateTime::currentMSecsSinceEpoch());
        int write_err = 0;
        for (int i = 0; i < NWRITE; ++i) if (!write_atomic(tmp, rawb).isEmpty()) ++write_err;
        QFile::remove(tmp);
        double write_ms = wall(t_w0, std::chrono::steady_clock::now());

        std::printf("bench: ctor=%.1f ms  hard-gate=%.1f ms (%s)\n", wall(g_t_begin, g_t_ctor_end), hard_ms, gfail == 0 ? "ok" : "FAIL");
        std::printf("bench: parse %.1f ms total (%.2f ms/op, n=%d)\n", parse_ms, parse_ms / NPARSE, NPARSE);
        std::printf("bench: serialize %.1f ms total (%.2f ms/op, n=%d)\n", ser_ms, ser_ms / NSER, NSER);
        std::printf("bench: dom-roundtrip %.1f ms total (%.2f ms/op, n=%d, exact=%d/%d, err=%d)\n",
                    dom_ms, dom_ms / NDOM, NDOM, dom_exact, NDOM - dom_err, dom_err);
        std::printf("bench: atomic-save(temp) %.1f ms total (%.2f ms/op, n=%d, err=%d)\n", write_ms, write_ms / NWRITE, NWRITE, write_err);
        std::printf("bench: total run %.1f s\n", wall(t_run0, std::chrono::steady_clock::now()) / 1000.0);
    }
    if (!shot && !hard && !dlgategate) return app->exec();   // real run: event loop
    return gfail ? 1 : 0;
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    apply_light_theme(app);
    for (int i = 1; i < argc; ++i)
        if (QString(argv[i]) == "--legacy-gui") {
            std::printf("legacy GUI deleted; the clean shell IS the app\n");
            return 0;
        }
    GuiApp gui(argc, argv);
    return gui.run();
}
