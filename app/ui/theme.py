STYLE = r"""
* { font-family: "Segoe UI"; }
QMainWindow { background: #0B0D10; color: #EDF0F4; }
QWidget { background: transparent; color: #EDF0F4; }
#appShell { background: qradialgradient(cx:.82,cy:.08,radius:1.05,fx:.82,fy:.08, stop:0 #151228, stop:.43 #090B14, stop:1 #0B0D10); }
QLabel { background: transparent; }
QToolTip { background: #171C29; color: #F5F8FF; border: 1px solid #34415D; padding: 6px; }
#sidebar { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #101318, stop:1 #151920); border-right: 1px solid #292E36; }
#globalBar { background: rgba(16,19,24,238); border-bottom: 1px solid #292E36; }
#globalProfile { color: #F4F7FF; font-size: 12px; font-weight: 750; }
QLabel[rail="true"] { color: #808793; font-size: 10px; font-weight: 750; }
QLabel[rail="true"][good="true"] { color: #BFC7D2; }
#brandTitle { font-size: 20px; font-weight: 700; color: #F7F9FF; }
#brandSub { color: #71809A; font-size: 11px; }
#reasonBanner { background: #15191F; border: 1px solid #2A3039; border-radius: 10px; color: #C9CED6; padding: 11px 15px; font-weight: 600; }
QPushButton { border: 1px solid #2B354A; border-radius: 11px; padding: 10px 15px; background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #20283A, stop:1 #171D2A); color: #D8E1F1; font-weight: 600; }
QPushButton:hover { border-color: #526483; background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #2B354B, stop:1 #20283A); color: white; }
QPushButton:pressed, QPushButton[pressPulse="true"] { border: 2px solid #AEB7C6; background: #2A3039; color: white; padding: 9px 14px; }
QPushButton:disabled { color: #525C70; background: #121722; }
QPushButton[busy="true"] { color: #F5F8FF; background: #242C3B; border-color: #AEB7C6; padding-left: 31px; }
QPushButton[nav="true"] { text-align: left; padding: 12px 15px; background: transparent; }
QPushButton[nav="true"]:hover { background: #151B29; }
QPushButton[nav="true"][active="true"] { background: #20252C; color: #EDF1F7; border-left: 3px solid #AEB7C6; }
QPushButton[primary="true"] { border-color: #C3CBD6; background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #ADB6C4, stop:1 #7F8998); color: #0B0D10; font-weight: 750; }
QPushButton[primary="true"]:hover { background: #CBD2DC; }
QPushButton[activeState="true"] { border-color: #AEB7C6; background: #293039; color: #F0F3F7; }
QPushButton[danger="true"] { background: #3A1D26; color: #FF9CAC; }
QLabel[heading="true"] { font-size: 28px; font-weight: 700; color: #F8FAFF; }
QLabel[subtle="true"] { color: #7E8BA3; }
QLabel[section="true"] { color: #B7BEC9; font-size: 10px; font-weight: 800; letter-spacing: 1px; padding-top: 14px; }
#actionFeedback { background: #20252C; border: 1px solid #AEB7C6; border-radius: 13px; color: #F6F9FF; padding: 12px 18px; font-weight: 700; }
QFrame[panel="true"] { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 rgba(29,38,55,218), stop:.42 #101622, stop:1 rgba(16,22,34,235)); border: 1px solid #2B3850; border-radius: 17px; }
QFrame[card="true"] { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 rgba(37,48,71,210), stop:1 #131A28); border: 1px solid #32415D; border-radius: 15px; }
QFrame[card="true"][selected="true"] { background: #262C34; border: 2px solid #AEB7C6; }
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox { background: #111824; border: 1px solid #28344B; border-radius: 8px; padding: 9px; selection-background-color: #6D7CFF; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus { border: 1px solid #AEB7C6; }
QSlider::groove:horizontal { height: 6px; background: #202B3D; border-radius: 3px; }
QSlider::sub-page:horizontal { background: #AEB7C6; border-radius: 3px; }
QSlider::handle:horizontal { width: 18px; margin: -6px 0; background: #EEF1F5; border: 2px solid #AEB7C6; border-radius: 9px; }
QListWidget { background: #0C111C; border: 1px solid #202A3D; border-radius: 10px; padding: 6px; outline: 0; }
QListWidget::item { padding: 12px; border-radius: 7px; }
QListWidget::item:selected { background: #24345A; color: #FFFFFF; }
QCheckBox { spacing: 9px; color: #CFD8E8; background: transparent; }
QScrollArea { border: 0; background: transparent; }
QScrollBar:vertical { width: 9px; background: transparent; }
QScrollBar::handle:vertical { background: #2A354A; border-radius: 4px; min-height: 30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QTabWidget::pane { border: 0; }
QTabBar::tab { background: transparent; color: #75839B; padding: 10px 18px; }
QTabBar::tab:selected { color: #EDF1F7; border-bottom: 2px solid #AEB7C6; }
QDialog { background: #0D111B; }
QMessageBox { background: #101622; }
QMenu { background: #141B28; border: 1px solid #34425B; border-radius: 10px; padding: 6px; }
QMenu::item { padding: 9px 18px; border-radius: 7px; }
QMenu::item:selected { background: #273451; color: white; }
"""


THEMES = {
    "Midnight Glass": {
        "accent": "#AEB7C6", "base": "#0B0D10", "sidebar": "#101318",
        "panel": "#151920", "card": "#1A1F26", "field": "#151A20",
        "border": "#292E36", "soft": "#20252C", "selected": "#262C34",
        "text": "#EDF0F4", "subtle": "#808793", "backdrop1": "#151228", "backdrop2": "#090B14",
    },
    "Obsidian": {
        "accent": "#C7CBD2", "base": "#050607", "sidebar": "#090A0D",
        "panel": "#0E1014", "card": "#13161B", "field": "#101216",
        "border": "#242830", "soft": "#181C22", "selected": "#252A31",
        "text": "#F0F2F5", "subtle": "#7E8490", "backdrop1": "#18191C", "backdrop2": "#050607",
    },
    "Frost": {
        "accent": "#C7D5E5", "base": "#10151B", "sidebar": "#151C24",
        "panel": "#1B242E", "card": "#222D39", "field": "#19222C",
        "border": "#384757", "soft": "#293541", "selected": "#344454",
        "text": "#F1F5F9", "subtle": "#91A0B0", "backdrop1": "#26384B", "backdrop2": "#10151B",
    },
    "Graphite": {
        "accent": "#D3D8E2", "base": "#0C0D0F", "sidebar": "#121316",
        "panel": "#191B1F", "card": "#1D2025", "field": "#17191D",
        "border": "#30343C", "soft": "#24272D", "selected": "#30343D",
        "text": "#F0F2F5", "subtle": "#858B95", "backdrop1": "#292D35", "backdrop2": "#0C0D0F",
    },
    "Titanium": {
        "accent": "#A9B0BA", "base": "#121417", "sidebar": "#191C20",
        "panel": "#202329", "card": "#262A30", "field": "#1D2025",
        "border": "#3A3F48", "soft": "#2C3037", "selected": "#3A404A",
        "text": "#F2F3F5", "subtle": "#939AA4", "backdrop1": "#353A42", "backdrop2": "#121417",
    },
    "Aurora": {"accent":"#61E6B4", "base":"#07100E", "sidebar":"#0B1714", "panel":"#10201C", "card":"#152821", "field":"#10211C", "border":"#28463E", "soft":"#19342D", "selected":"#174237", "text":"#EEF7F4", "subtle":"#7F998F", "backdrop1":"#123A35", "backdrop2":"#07100E"},
    "Cobalt": {"accent":"#73A7FF", "base":"#080C14", "sidebar":"#0D1320", "panel":"#111A2A", "card":"#162238", "field":"#111B2B", "border":"#293B5A", "soft":"#1B2940", "selected":"#1D3457", "text":"#EFF4FC", "subtle":"#8190A9", "backdrop1":"#163465", "backdrop2":"#080C14"},
    "Ember": {"accent":"#FF9B62", "base":"#120B08", "sidebar":"#1A100C", "panel":"#241711", "card":"#2C1C15", "field":"#251812", "border":"#4B3023", "soft":"#362219", "selected":"#4A2B1E", "text":"#FAF2EC", "subtle":"#A18A7E", "backdrop1":"#5A2412", "backdrop2":"#120B08"},
    "Rose": {"accent":"#F092BE", "base":"#120A11", "sidebar":"#1A0E18", "panel":"#241421", "card":"#2A1827", "field":"#24131F", "border":"#4A2942", "soft":"#352032", "selected":"#48203A", "text":"#FAF0F6", "subtle":"#9C8493", "backdrop1":"#562045", "backdrop2":"#120A11"},
    "Neon Dusk": {"accent":"#A78BFA", "base":"#090713", "sidebar":"#100C20", "panel":"#17112A", "card":"#21173A", "field":"#171128", "border":"#3C2B62", "soft":"#281D43", "selected":"#3A245E", "text":"#F5F0FF", "subtle":"#9C8DB4", "backdrop1":"#3D1768", "backdrop2":"#07142B"},
    "Ocean Depth": {"accent":"#4DDAE8", "base":"#041013", "sidebar":"#07191E", "panel":"#0B242A", "card":"#102F36", "field":"#0A2228", "border":"#21434B", "soft":"#12343C", "selected":"#15515B", "text":"#ECFAFC", "subtle":"#7E9EA4", "backdrop1":"#064D59", "backdrop2":"#041013"},
    "Solar Flare": {"accent":"#FFD166", "base":"#100A08", "sidebar":"#1A100D", "panel":"#251713", "card":"#302019", "field":"#221611", "border":"#52382A", "soft":"#3B271E", "selected":"#5A3B20", "text":"#FFF7E9", "subtle":"#AA9383", "backdrop1":"#6A2B13", "backdrop2":"#1A0A14"},
    "Electric Lime": {"accent":"#B8F04A", "base":"#080D08", "sidebar":"#0D160D", "panel":"#152215", "card":"#1C2C1A", "field":"#142013", "border":"#334B2D", "soft":"#21351E", "selected":"#324D28", "text":"#F4FBEF", "subtle":"#8EA087", "backdrop1":"#264D16", "backdrop2":"#080D08"},
}


def build_style(theme_name: str, custom_accent: str | None = None,
                chroma_accents: bool = False) -> str:
    palette = THEMES.get(theme_name, THEMES["Midnight Glass"])
    accent = (custom_accent or palette["accent"]) if chroma_accents else "#AEB7C6"
    replacements = {
        "#0B0D10": palette["base"], "#080B12": palette["base"],
        "#090C14": palette["base"], "#101318": palette["sidebar"],
        "#0D111C": palette["sidebar"], "#151920": palette["panel"],
        "#101622": palette["panel"],
        "#131A28": palette["card"], "#111824": palette["field"],
        "#1D2637": palette["border"], "#171D2A": palette["soft"],
        "#182542": palette["selected"], "#AEB7C6": accent,
        "#78A6FF": accent, "#6D7CFF": accent, "#9BBCFF": accent,
        "#90B4FF": accent,
        "#EDF0F4": palette["text"], "#EAF0FA": palette["text"],
        "#F8FAFF": palette["text"], "#F7F9FF": palette["text"],
        "#808793": palette["subtle"], "#7E8BA3": palette["subtle"],
        "#151228": palette.get("backdrop1", palette["panel"]),
        "#090B14": palette.get("backdrop2", palette["base"]),
    }
    result = STYLE
    for source, destination in replacements.items():
        result = result.replace(source, destination)
    return result
