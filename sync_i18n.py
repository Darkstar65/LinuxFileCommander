import xml.etree.ElementTree as ET

t_map = {
    "fr": {
        "&Datei": "&Fichier", "F3 Ansehen": "F3 Afficher", "F4 Editieren": "F4 Éditer", "F5 Kopieren": "F5 Copier",
        "F6 Verschieben/Umbenennen": "F6 Déplacer/Renommer", "F6 Verschieben/Umb.": "F6 Déplacer/Ren.",
        "F7 Neues Verzeichnis": "F7 Nouveau dossier", "F7 Verzeichnis": "F7 Dossier", "F8 Löschen": "F8 Supprimer",
        "F9 Neue Datei": "F9 Nouveau fichier", "F10 Packen": "F10 Compresser", "F11 Entpacken": "F11 Extraire",
        "Beenden": "Quitter", "&Markieren": "&Sélection", "Alle markieren": "Tout sélectionner", "Alle auswählen": "Tout sélectionner",
        "Auswahl umkehren": "Inverser la sélection", "Verzeichnisse vergleichen": "Comparer les répertoires",
        "&Befehle": "&Commandes", "Dateien suchen...": "Rechercher des fichiers...", "Dateisuche (z. B. *.pdf)...": "Recherche rapide (ex. *.pdf)...",
        "Suchen": "Rechercher", "Systray": "Zone de notification", "Netzlaufwerk / SFTP verbinden...": "Connecter un lecteur réseau / SFTP...",
        "Pfad in Zwischenablage kopieren": "Copier le chemin dans le presse-papiers", "Eigenschaften...": "Propriétés...",
        "&Ansicht": "&Affichage", "Theme: Hell (Standard)": "Thème : Clair (Défaut)", "Theme: Dunkel (Dark Mode)": "Thème : Sombre (Dark Mode)",
        "Theme: Klassisch (Blau)": "Thème : Classique (Bleu)", "Integriertes Terminal": "Terminal intégré",
        "&Extras": "&Outils", "Fotobetrachter / Diashow...": "Visionneuse d'images / Diaporama...", "Videobetrachter...": "Lecteur vidéo...",
        "Grafikkonvertierung...": "Convertisseur d'images...", "Duplikat-Finder...": "Recherche de doublons...",
        "Shutdown-Timer...": "Minuteur d'arrêt...", "Adressverwaltung...": "Carnet d'adresses...", "&Hilfe": "&Aide",
        "Über Linux FileCommander": "À propos de Linux FileCommander", "Anhalten Alt+H": "Arrêter Alt+H",
        "Shutdown nach Job": "Éteindre après la tâche", "Bereit": "Prêt", "Wiederherstellen": "Restaurer",
        "Kopieren": "Copier", "Löschen": "Supprimer", "Eigenschaften": "Propriétés"
    },
    "es": {
        "&Datei": "&Archivo", "F3 Ansehen": "F3 Ver", "F4 Editieren": "F4 Editar", "F5 Kopieren": "F5 Copiar",
        "F6 Verschieben/Umbenennen": "F6 Mover/Renombrar", "F6 Verschieben/Umb.": "F6 Mover/Ren.",
        "F7 Neues Verzeichnis": "F7 Nuevo directorio", "F7 Verzeichnis": "F7 Carpeta", "F8 Löschen": "F8 Eliminar",
        "F9 Neue Datei": "F9 Nuevo archivo", "F10 Packen": "F10 Comprimir", "F11 Entpacken": "F11 Extraer",
        "Beenden": "Salir", "&Markieren": "&Seleccionar", "Alle markieren": "Seleccionar todo", "Alle auswählen": "Seleccionar todo",
        "Auswahl umkehren": "Invertir selección", "Verzeichnisse vergleichen": "Comparar directorios",
        "&Befehle": "&Comandos", "Dateien suchen...": "Buscar archivos...", "Dateisuche (z. B. *.pdf)...": "Búsqueda rápida (ej. *.pdf)...",
        "Suchen": "Buscar", "Systray": "Bandeja", "Netzlaufwerk / SFTP verbinden...": "Conectar unidad de red / SFTP...",
        "Pfad in Zwischenablage kopieren": "Copiar ruta al portapapeles", "Eigenschaften...": "Propiedades...",
        "&Ansicht": "&Ver", "Theme: Hell (Standard)": "Tema: Claro (Predeterminado)", "Theme: Dunkel (Dark Mode)": "Tema: Oscuro (Dark Mode)",
        "Theme: Klassisch (Blau)": "Tema: Clásico (Azul)", "Integriertes Terminal": "Terminal integrada",
        "&Extras": "&Herramientas", "Fotobetrachter / Diashow...": "Visor de imágenes / Presentación...", "Videobetrachter...": "Reproductor de vídeo...",
        "Grafikkonvertierung...": "Conversor de imágenes...", "Duplikat-Finder...": "Buscador de duplicados...",
        "Shutdown-Timer...": "Temporizador de apagado...", "Adressverwaltung...": "Libreta de direcciones...", "&Hilfe": "&Ayuda",
        "Über Linux FileCommander": "Acerca de Linux FileCommander", "Anhalten Alt+H": "Detener Alt+H",
        "Shutdown nach Job": "Apagar al finalizar", "Bereit": "Listo", "Wiederherstellen": "Restaurar",
        "Kopieren": "Copiar", "Löschen": "Eliminar", "Eigenschaften": "Propiedades"
    },
    "zh_CN": {
        "&Datei": "文件(&F)", "F3 Ansehen": "F3 查看", "F4 Editieren": "F4 编辑", "F5 Kopieren": "F5 复制",
        "F6 Verschieben/Umbenennen": "F6 移动/重命名", "F6 Verschieben/Umb.": "F6 移动/重命名",
        "F7 Neues Verzeichnis": "F7 新建目录", "F7 Verzeichnis": "F7 新建目录", "F8 Löschen": "F8 删除",
        "F9 Neue Datei": "F9 新建文件", "F10 Packen": "F10 打包", "F11 Entpacken": "F11 解压",
        "Beenden": "退出", "&Markieren": "选择(&S)", "Alle markieren": "全选", "Alle auswählen": "全选",
        "Auswahl umkehren": "反选", "Verzeichnisse vergleichen": "比较目录",
        "&Befehle": "命令(&C)", "Dateien suchen...": "搜索文件...", "Dateisuche (z. B. *.pdf)...": "快速搜索（例如 *.pdf）...",
        "Suchen": "搜索", "Systray": "系统托盘", "Netzlaufwerk / SFTP verbinden...": "连接网络驱动器 / SFTP...",
        "Pfad in Zwischenablage kopieren": "复制路径到剪贴板", "Eigenschaften...": "属性...",
        "&Ansicht": "视图(&V)", "Theme: Hell (Standard)": "主题：浅色（默认）", "Theme: Dunkel (Dark Mode)": "主题：深色（暗黑模式）",
        "Theme: Klassisch (Blau)": "主题：经典（蓝色）", "Integriertes Terminal": "集成终端",
        "&Extras": "工具(&T)", "Fotobetrachter / Diashow...": "图像查看器 / 幻灯片...", "Videobetrachter...": "视频播放器...",
        "Grafikkonvertierung...": "批量图像转换...", "Duplikat-Finder...": "重复文件查找器...",
        "Shutdown-Timer...": "定时关机...", "Adressverwaltung...": "通讯录...", "&Hilfe": "帮助(&H)",
        "Über Linux FileCommander": "关于 Linux FileCommander", "Anhalten Alt+H": "停止 Alt+H",
        "Shutdown nach Job": "任务完成后关机", "Bereit": "就绪", "Wiederherstellen": "恢复窗口",
        "Kopieren": "复制", "Löschen": "删除", "Eigenschaften": "属性"
    },
    "ja": {
        "&Datei": "ファイル(&F)", "F3 Ansehen": "F3 表示", "F4 Editieren": "F4 編集", "F5 Kopieren": "F5 コピー",
        "F6 Verschieben/Umbenennen": "F6 移動/名前変更", "F6 Verschieben/Umb.": "F6 移動/名前変更",
        "F7 Neues Verzeichnis": "F7 新規ディレクトリ", "F7 Verzeichnis": "F7 フォルダ作成", "F8 Löschen": "F8 削除",
        "F9 Neue Datei": "F9 新規ファイル", "F10 Packen": "F10 圧縮", "F11 Entpacken": "F11 展開",
        "Beenden": "終了", "&Markieren": "選択(&S)", "Alle markieren": "すべて選択", "Alle auswählen": "すべて選択",
        "Auswahl umkehren": "選択を反転", "Verzeichnisse vergleichen": "ディレクトリ比較",
        "&Befehle": "コマンド(&C)", "Dateien suchen...": "ファイル検索...", "Dateisuche (z. B. *.pdf)...": "クイック検索 (例: *.pdf)...",
        "Suchen": "検索", "Systray": "トレイ格納", "Netzlaufwerk / SFTP verbinden...": "ネットワークドライブ / SFTP 接続...",
        "Pfad in Zwischenablage kopieren": "パスをクリップボードにコピー", "Eigenschaften...": "プロパティ...",
        "&Ansicht": "表示(&V)", "Theme: Hell (Standard)": "テーマ: ライト (標準)", "Theme: Dunkel (Dark Mode)": "テーマ: ダーク (ダークモード)",
        "Theme: Klassisch (Blau)": "テーマ: クラシック (ブルー)", "Integriertes Terminal": "統合ターミナル",
        "&Extras": "ツール(&T)", "Fotobetrachter / Diashow...": "画像ビューア / スライドショー...", "Videobetrachter...": "ビデオプレーヤー...",
        "Grafikkonvertierung...": "画像一括変換...", "Duplikat-Finder...": "重複ファイル検索...",
        "Shutdown-Timer...": "シャットダウンタイマー...", "Adressverwaltung...": "住所録...", "&Hilfe": "ヘルプ(&H)",
        "Über Linux FileCommander": "Linux FileCommander について", "Anhalten Alt+H": "中止 Alt+H",
        "Shutdown nach Job": "完了後にシャットダウン", "Bereit": "準備完了", "Wiederherstellen": "元に戻す",
        "Kopieren": "コピー", "Löschen": "削除", "Eigenschaften": "プロパティ"
    }
}

for lang, mapping in t_map.items():
    p = f"translations/lfc_{lang}.ts"
    tree = ET.parse(p)
    root = tree.getroot()
    for msg in root.findall(".//message"):
        s = msg.find("source")
        t = msg.find("translation")
        src = s.text or ""
        if src in mapping:
            t.text = mapping[src]
            t.attrib.pop("type", None)
    tree.write(p, encoding="utf-8", xml_declaration=True)

print("Fertig!")

