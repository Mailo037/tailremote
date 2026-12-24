import Foundation

extension AppLanguage {
    // Newline-delimited UTF-8 localization tables (one key list and one value block per language).
    static let strings: [String: [String: String]] = {
        let keys = rawKeys.split(separator: "\n", omittingEmptySubsequences: false).map(String.init)
        var result: [String: [String: String]] = [:]
        result.reserveCapacity(rawTables.count)
        for (code, block) in rawTables {
            let values = block.split(separator: "\n", omittingEmptySubsequences: false)
            var table: [String: String] = [:]
            table.reserveCapacity(keys.count + (code == "en" ? englishOnlyStrings.count : 0))
            for (key, value) in zip(keys, values) {
                table[key] = String(value)
            }
            if code == "en" {
                for (key, value) in englishOnlyStrings {
                    table[key] = value
                }
            }
            result[code] = table
        }
        return result
    }()

    // English-only technical/backend errors (AppLanguage.t falls back to "en" automatically).
    private static let englishOnlyStrings: [String: String] = [
        "update.checkFailedTitle": "Update check failed",
        "alert.openFailed": "Could not open {name}",
        "alert.checkTailscale": "Check that both devices are connected to Tailscale.",
        "ai.updateFailed": "Couldn’t complete the update.",
    ]

    private static let rawKeys = """
    menu.local
    menu.connected
    menu.looking
    menu.noPeers
    menu.controlling
    menu.unavailable
    menu.open
    menu.connectTailscale
    menu.updateAvailable
    menu.quit
    share.copied
    update.downloading
    update.verifying
    update.installing
    update.upToDateTitle
    update.upToDateBody
    update.ok
    update.availableTitle
    update.now
    update.later
    ai.copy
    ai.copied
    hub.missingTitle
    hub.missing
    hub.failedTitle
    hub.failed
    """

    private static let rawTables: [(String, String)] = [
        ("en", """
        TailRemote · Local
        TailRemote · {count} connected
        Looking for desktops…
        No other TailRemote desktops online
        {name} · Controlling this Mac
        {name} · Unavailable
        Open TailRemote…
        Connect to Tailscale
        Update Available (v{version})…
        Quit TailRemote
        Copied
        Downloading v{version}… {pct}%
        Verifying update…
        Installing & restarting…
        You’re up to date
        TailRemote {version} is currently the newest version available.
        OK
        Update Available (v{version})
        Update Now
        Later
        Copy for AI
        Copied · Paste to AI
        The TailRemote window is missing
        Reinstall TailRemote. Sharing keeps working without the window.
        The TailRemote window did not open
        Try again or restart TailRemote. Sharing keeps working without the window.
        """),
        ("zh-Hans", """
        TailRemote · 仅本地
        TailRemote · {count} 个连接
        正在查找设备…
        暂无其他在线的 TailRemote 设备
        {name} · 正在控制此 Mac
        {name} · 不可用
        打开 TailRemote…
        连接 Tailscale
        发现新版本 (v{version})…
        退出 TailRemote
        已复制
        正在下载 v{version}… {pct}%
        正在校验安装包…
        正在安装并重启…
        已是最新版本
        TailRemote {version} 已是当前最新版本。
        好
        发现新版本 (v{version})
        立即更新
        稍后
        复制给 AI 排错
        已复制 · 粘贴给 AI
        缺少 TailRemote 窗口
        请重新安装 TailRemote。没有窗口时共享仍可使用。
        TailRemote 窗口未能打开
        请重试或重新启动 TailRemote。没有窗口时共享仍可使用。
        """),
        ("zh-Hant", """
        TailRemote · 僅本機
        TailRemote · {count} 個已連線
        正在搜尋裝置…
        目前無其他線上 TailRemote 裝置
        {name} · 正在控制此 Mac
        {name} · 無法使用
        開啟 TailRemote…
        連線至 Tailscale
        有新版本可用 (v{version})…
        結束 TailRemote
        已複製
        正在下載 v{version}… {pct}%
        正在驗證更新…
        正在安裝並重新啟動…
        已是最新版本
        TailRemote {version} 已是目前最新版本。
        好
        有新版本可用 (v{version})
        立即更新
        稍後
        複製給 AI 診斷
        已複製 · 貼給 AI
        缺少 TailRemote 視窗
        請重新安裝 TailRemote。沒有視窗時仍可繼續共享。
        無法開啟 TailRemote 視窗
        請再試一次或重新啟動 TailRemote。沒有視窗時仍可繼續共享。
        """),
        ("ja", """
        TailRemote · ローカル
        TailRemote · {count} 件接続中
        デバイスを検索中…
        他にオンラインの TailRemote デバイスはありません
        {name} · この Mac を操作中
        {name} · 利用不可
        TailRemote を開く…
        Tailscale に接続
        アップデートあり (v{version})…
        TailRemote を終了
        コピー済み
        v{version} をダウンロード中… {pct}%
        アップデートを検証中…
        インストールして再起動中…
        最新バージョンです
        TailRemote {version} は現在最新です。
        OK
        アップデートあり (v{version})
        今すぐアップデート
        後で
        AI 診断用にコピー
        コピー済み · AI に貼り付け
        TailRemote のウインドウが見つかりません
        TailRemote を再インストールしてください。ウインドウがなくても共有は続きます。
        TailRemote のウインドウを開けませんでした
        もう一度試すか、TailRemote を再起動してください。ウインドウがなくても共有は続きます。
        """),
        ("ko", """
        TailRemote · 로컬
        TailRemote · {count}개 연결됨
        기기 검색 중…
        온라인 상태인 다른 TailRemote 기기가 없습니다
        {name} · 이 Mac 제어 중
        {name} · 사용 불가
        TailRemote 열기…
        Tailscale 연결
        업데이트 가능 (v{version})…
        TailRemote 종료
        복사됨
        v{version} 다운로드 중… {pct}%
        업데이트 검증 중…
        설치 및 재시작 중…
        최신 버전입니다
        현재 최신 버전(TailRemote {version})을 사용 중입니다.
        확인
        업데이트 가능 (v{version})
        지금 업데이트
        나중에
        AI용으로 복사
        복사됨 · AI에 붙여넣기
        TailRemote 창이 없습니다
        TailRemote를 다시 설치하세요. 창이 없어도 공유는 계속됩니다.
        TailRemote 창을 열지 못했습니다
        다시 시도하거나 TailRemote를 다시 시작하세요. 창이 없어도 공유는 계속됩니다.
        """),
        ("de", """
        TailRemote · Lokal
        TailRemote · {count} verbunden
        Suche nach Desktops…
        Keine weiteren TailRemote-Geräte online
        {name} · Steuert diesen Mac
        {name} · Nicht verfügbar
        TailRemote öffnen…
        Mit Tailscale verbinden
        Update verfügbar (v{version})…
        TailRemote beenden
        Kopiert
        v{version} wird geladen… {pct}%
        Update wird überprüft…
        Wird installiert & neu gestartet…
        Auf dem neuesten Stand
        TailRemote {version} ist die neueste Version.
        OK
        Update verfügbar (v{version})
        Jetzt aktualisieren
        Später
        Für KI kopieren
        Kopiert · In KI einfügen
        Das TailRemote-Fenster fehlt
        Installiere TailRemote neu. Die Freigabe funktioniert auch ohne das Fenster.
        Das TailRemote-Fenster wurde nicht geöffnet
        Versuche es erneut oder starte TailRemote neu. Die Freigabe funktioniert auch ohne das Fenster.
        """),
        ("fr", """
        TailRemote · Local
        TailRemote · {count} connecté(s)
        Recherche d’appareils…
        Aucun autre appareil TailRemote en ligne
        {name} · Contrôle ce Mac
        {name} · Indisponible
        Ouvrir TailRemote…
        Se connecter à Tailscale
        Mise à jour disponible (v{version})…
        Quitter TailRemote
        Copié
        Téléchargement de v{version}… {pct}\u{00A0}%
        Vérification…
        Installation et redémarrage…
        À jour
        TailRemote {version} est la dernière version disponible.
        OK
        Mise à jour disponible (v{version})
        Mettre à jour
        Plus tard
        Copier pour l’IA
        Copié · Coller dans l’IA
        La fenêtre TailRemote est introuvable
        Réinstallez TailRemote. Le partage fonctionne aussi sans la fenêtre.
        La fenêtre TailRemote ne s’est pas ouverte
        Réessayez ou redémarrez TailRemote. Le partage fonctionne aussi sans la fenêtre.
        """),
        ("es", """
        TailRemote · Local
        TailRemote · {count} conectado(s)
        Buscando equipos…
        No hay otros equipos TailRemote en línea
        {name} · Controlando este Mac
        {name} · No disponible
        Abrir TailRemote…
        Conectar a Tailscale
        Actualización disponible (v{version})…
        Salir de TailRemote
        Copiado
        Descargando v{version}… {pct}%
        Verificando actualización…
        Instalando y reiniciando…
        Estás al día
        TailRemote {version} es la versión más reciente.
        Aceptar
        Actualización disponible (v{version})
        Actualizar ahora
        Más tarde
        Copiar para IA
        Copiado · Pegar en IA
        Falta la ventana de TailRemote
        Vuelve a instalar TailRemote. El uso compartido funciona también sin la ventana.
        La ventana de TailRemote no se abrió
        Inténtalo de nuevo o reinicia TailRemote. El uso compartido funciona también sin la ventana.
        """),
        ("pt", """
        TailRemote · Local
        TailRemote · {count} conectado(s)
        Procurando computadores…
        Nenhum outro computador TailRemote online
        {name} · Controlando este Mac
        {name} · Indisponível
        Abrir TailRemote…
        Conectar ao Tailscale
        Atualização disponível (v{version})…
        Encerrar TailRemote
        Copiado
        Baixando v{version}… {pct}%
        Verificando atualização…
        Instalando e reiniciando…
        Tudo atualizado
        TailRemote {version} já é a versão mais recente.
        OK
        Atualização disponível (v{version})
        Atualizar agora
        Mais tarde
        Copiar para IA
        Copiado · Cole na IA
        A janela do TailRemote está faltando
        Reinstale o TailRemote. O compartilhamento funciona mesmo sem a janela.
        A janela do TailRemote não abriu
        Tente novamente ou reinicie o TailRemote. O compartilhamento funciona mesmo sem a janela.
        """),
    ]
}
