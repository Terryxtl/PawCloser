#pragma once
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>

namespace paw {
// Order matches the saved numbers. Append, never reorder.
enum class Language { Auto, Simplified, Traditional, English, Japanese, Korean, French, German, Spanish, Portuguese, Count };
inline constexpr int languageCount=int(Language::Count)-1;
// Each language is listed under its own name, whatever is on screen now.
inline constexpr const wchar_t* languageNames[]={
    L"简体中文",L"繁體中文",L"English",L"日本語",L"한국어",L"Français",L"Deutsch",L"Español",L"Português (Brasil)"
};
static_assert(std::size(languageNames)==languageCount);

// Every line the desktop app can show, in the order above. The compiler
// rejects a line that is missing a language.
#define PAW_TEXT(X) \
/* Tray and camera */ \
X(TipMusic,L"正在分析系统声音",L"正在分析系統聲音",L"Listening to system audio",L"システム音声を解析中",L"시스템 소리 분석 중",L"Écoute du son du système",L"Systemton wird analysiert",L"Analizando el sonido del sistema",L"Analisando o som do sistema") \
X(TipKeys,L"正在显示键位和键名",L"正在顯示鍵位和鍵名",L"Showing the keys you press",L"押したキーを表示中",L"누른 키 표시 중",L"Touches frappées affichées",L"Gedrückte Tasten werden angezeigt",L"Mostrando las teclas pulsadas",L"Mostrando as teclas pressionadas") \
X(TipSync,L"键鼠同步（隐私模式）",L"鍵鼠同步（隱私模式）",L"Following keyboard and mouse (private)",L"キーボードとマウスに連動中（プライベート）",L"키보드·마우스 연동 중 (비공개)",L"Suit le clavier et la souris (privé)",L"Folgt Tastatur und Maus (privat)",L"Sigue el teclado y el ratón (privado)",L"Seguindo teclado e mouse (privado)") \
X(TipCamera,L"摄像头开启中，左键停止",L"攝影機開啟中，左鍵停止",L"Camera on, left-click to stop",L"カメラ使用中、左クリックで停止",L"카메라 켜짐, 왼쪽 클릭으로 중지",L"Caméra active, clic gauche pour arrêter",L"Kamera an, Linksklick beendet",L"Cámara activa, clic izquierdo para detener",L"Câmera ligada, clique esquerdo para parar") \
X(CameraOffTitle,L"摄像头已关闭",L"攝影機已關閉",L"Camera is off",L"カメラを停止しました",L"카메라가 꺼졌습니다",L"Caméra désactivée",L"Kamera ist aus",L"Cámara desactivada",L"Câmera desligada") \
X(CameraOffBody,L"请检查本地视觉包、设备编号和相机权限，关闭占用程序后从托盘重试。",L"請檢查本機視覺套件、裝置編號和相機權限，關閉佔用的程式後從系統匣重試。",L"Check the local vision package, device number and camera permission. Close other apps using the camera, then try again from the tray.",L"ローカル認識パッケージ、デバイス番号、カメラの権限を確認し、カメラを使用中のアプリを閉じてからトレイで再試行してください。",L"로컬 비전 패키지, 장치 번호, 카메라 권한을 확인하고 카메라를 쓰는 앱을 닫은 뒤 트레이에서 다시 시도하세요.",L"Vérifiez le module de vision local, le numéro de l’appareil et l’autorisation de la caméra. Fermez les autres applications qui l’utilisent, puis réessayez.",L"Prüfen Sie das lokale Bildpaket, die Gerätenummer und die Kameraberechtigung. Schließen Sie andere Kamera-Apps und versuchen Sie es erneut.",L"Compruebe el paquete de visión local, el número de dispositivo y el permiso de cámara. Cierre otras aplicaciones que la usen e inténtelo de nuevo.",L"Verifique o pacote de visão local, o número do dispositivo e a permissão da câmera. Feche outros apps que a usam e tente de novo.") \
X(CameraConsent,L"仅本次使用摄像头在本机识别手势。不录制、不上传、不使用麦克风。\n开启时托盘变为黄色警告图标，左键可立即停止。是否开启？",L"僅本次使用攝影機在本機辨識手勢。不錄製、不上傳、不使用麥克風。\n開啟時系統匣變為黃色警告圖示，左鍵可立即停止。是否開啟？",L"The camera recognises gestures on this PC, for this session only. Nothing is recorded or uploaded and the microphone is not used.\nThe tray icon turns yellow while it is on. Left-click it to stop at once. Turn on the camera?",L"今回のみ、カメラでこの PC 上のジェスチャーを認識します。録画、送信、マイクの使用はしません。\n使用中はトレイアイコンが黄色になり、左クリックですぐ停止できます。カメラをオンにしますか？",L"이번 실행에만 카메라로 이 PC에서 손짓을 인식합니다. 녹화하거나 업로드하지 않으며 마이크도 쓰지 않습니다.\n켜진 동안 트레이 아이콘이 노란색이 되고 왼쪽 클릭으로 바로 끌 수 있습니다. 카메라를 켤까요?",L"La caméra reconnaît les gestes sur ce PC, pour cette session uniquement. Rien n’est enregistré ni envoyé et le micro n’est pas utilisé.\nL’icône de notification devient jaune. Un clic gauche l’arrête aussitôt. Activer la caméra ?",L"Die Kamera erkennt Gesten auf diesem PC, nur für diese Sitzung. Nichts wird aufgezeichnet oder hochgeladen, das Mikrofon bleibt aus.\nDas Infobereichssymbol wird gelb. Ein Linksklick beendet sofort. Kamera einschalten?",L"La cámara reconoce gestos en este PC, solo durante esta sesión. No se graba ni se envía nada y no se usa el micrófono.\nEl icono de la bandeja se vuelve amarillo. Un clic izquierdo la detiene al instante. ¿Activar la cámara?",L"A câmera reconhece gestos neste PC, só nesta sessão. Nada é gravado ou enviado e o microfone não é usado.\nO ícone da bandeja fica amarelo. Um clique esquerdo para na hora. Ligar a câmera?") \
X(CameraStop,L"立即停止摄像头",L"立即停止攝影機",L"Stop camera now",L"カメラを今すぐ停止",L"카메라 바로 끄기",L"Arrêter la caméra",L"Kamera sofort beenden",L"Detener la cámara",L"Parar a câmera agora") \
X(CameraStart,L"开启摄像头（仅本次）…",L"開啟攝影機（僅本次）…",L"Turn on camera (this session)…",L"カメラをオン（今回のみ）…",L"카메라 켜기 (이번만)…",L"Activer la caméra (cette session)…",L"Kamera einschalten (diese Sitzung)…",L"Activar la cámara (esta sesión)…",L"Ligar a câmera (esta sessão)…") \
X(GestureOptions,L"手势设置（本次运行）",L"手勢設定（本次執行）",L"Gestures (this session)",L"ジェスチャー設定（今回のみ）",L"손짓 설정 (이번 실행)",L"Gestes (cette session)",L"Gesten (diese Sitzung)",L"Gestos (esta sesión)",L"Gestos (esta sessão)") \
X(DeviceNumber,L"设备编号",L"裝置編號",L"Device number",L"デバイス番号",L"장치 번호",L"Numéro de l’appareil",L"Gerätenummer",L"Número de dispositivo",L"Número do dispositivo") \
X(StopFirst,L"（先停止再更改）",L"（先停止再變更）",L" (stop the camera to change)",L"（変更はカメラ停止後）",L" (카메라를 끈 뒤 변경)",L" (arrêtez d’abord la caméra)",L" (Kamera zuerst beenden)",L" (detenga antes la cámara)",L" (pare a câmera para mudar)") \
X(Sensitivity,L"灵敏度",L"靈敏度",L"Sensitivity",L"感度",L"감도",L"Sensibilité",L"Empfindlichkeit",L"Sensibilidad",L"Sensibilidade") \
X(Low,L"低",L"低",L"Low",L"低",L"낮음",L"Faible",L"Niedrig",L"Baja",L"Baixa") \
X(Standard,L"标准",L"標準",L"Normal",L"標準",L"보통",L"Normale",L"Normal",L"Normal",L"Normal") \
X(High,L"高",L"高",L"High",L"高",L"높음",L"Élevée",L"Hoch",L"Alta",L"Alta") \
X(Mirror,L"镜像左右",L"鏡像左右",L"Mirror left and right",L"左右を反転",L"좌우 반전",L"Inverser gauche et droite",L"Links und rechts spiegeln",L"Invertir izquierda y derecha",L"Espelhar esquerda e direita") \
X(PurrOnPet,L"抚摸时播放呼噜声",L"撫摸時播放呼嚕聲",L"Purr when petted",L"なでるとゴロゴロ鳴く",L"쓰다듬으면 골골거리기",L"Ronronner sous les caresses",L"Beim Streicheln schnurren",L"Ronronear al acariciar",L"Ronronar com carinho") \
/* Gestures, in the order of Gesture */ \
X(GestureBeckon,L"勾手召唤",L"勾手召喚",L"Beckon",L"手招き",L"손가락으로 부르기",L"Appel du doigt",L"Heranwinken",L"Llamar con el dedo",L"Chamar com o dedo") \
X(GestureTrack,L"指尖追踪",L"指尖追蹤",L"Follow fingertip",L"指先を追う",L"손끝 따라보기",L"Suivre le doigt",L"Fingerspitze folgen",L"Seguir el dedo",L"Seguir o dedo") \
X(GestureFive,L"停掌击掌",L"停掌擊掌",L"High five",L"ハイタッチ",L"하이파이브",L"Tope là",L"High five",L"Chocar los cinco",L"Toca aqui") \
X(GesturePet,L"近景抚摸",L"近景撫摸",L"Petting",L"なでる",L"쓰다듬기",L"Caresse",L"Streicheln",L"Acariciar",L"Carinho") \
X(GesturePush,L"推回工作台",L"推回工作台",L"Push back to the desk",L"机へ押し戻す",L"책상으로 밀기",L"Renvoyer au bureau",L"Zurück zum Tisch schieben",L"Empujar al escritorio",L"Empurrar para a mesa") \
X(GestureWave,L"挥手",L"揮手",L"Wave",L"手を振る",L"손 흔들기",L"Signe de la main",L"Winken",L"Saludar",L"Acenar") \
X(GesturePinch,L"捏合试探",L"捏合試探",L"Pinch",L"つまむ",L"손가락 집기",L"Pincement",L"Kneifen",L"Pellizco",L"Pinça") \
X(GestureThumb,L"竖拇指",L"豎拇指",L"Thumbs up",L"サムズアップ",L"엄지 척",L"Pouce levé",L"Daumen hoch",L"Pulgar arriba",L"Joinha") \
X(GesturePeace,L"剪刀手",L"剪刀手",L"Peace sign",L"ピースサイン",L"브이",L"Signe de paix",L"Peace-Zeichen",L"Signo de paz",L"Paz e amor") \
X(GestureFist,L"握拳",L"握拳",L"Fist",L"グー",L"주먹",L"Poing",L"Faust",L"Puño",L"Punho") \
X(GestureHeart,L"双手比心",L"雙手比心",L"Two-hand heart",L"両手ハート",L"두 손 하트",L"Cœur à deux mains",L"Herz mit beiden Händen",L"Corazón con las manos",L"Coração com as mãos") \
X(GesturePounce,L"快速指尖扑击",L"快速指尖撲擊",L"Quick finger pounce",L"素早い指に飛びつく",L"빠른 손끝 덮치기",L"Bond sur le doigt",L"Schnellen Finger anspringen",L"Saltar al dedo",L"Pular no dedo") \
/* Main menu */ \
X(Turntable,L"3D 转台",L"3D 轉台",L"3D turntable",L"3D ターンテーブル",L"3D 턴테이블",L"Plateau 3D",L"3D-Drehteller",L"Plataforma 3D",L"Plataforma 3D") \
X(Workbench,L"3D 互动工作台",L"3D 互動工作台",L"3D desk",L"3D デスク",L"3D 책상",L"Bureau 3D",L"3D-Schreibtisch",L"Escritorio 3D",L"Mesa 3D") \
X(DemoCycle,L"自动演示动作",L"自動示範動作",L"Play all poses",L"動作を自動再生",L"동작 자동 재생",L"Enchaîner les poses",L"Alle Posen abspielen",L"Reproducir poses",L"Reproduzir poses") \
X(Sit,L"坐下",L"坐下",L"Sit",L"座る",L"앉기",L"Assis",L"Sitzen",L"Sentarse",L"Sentar") \
X(Lie,L"趴下",L"趴下",L"Lie down",L"伏せる",L"엎드리기",L"Couché",L"Hinlegen",L"Tumbarse",L"Deitar") \
X(Crawl,L"低身爬行",L"低身爬行",L"Crawl",L"忍び歩き",L"낮게 기기",L"Ramper",L"Schleichen",L"Agazaparse",L"Rastejar") \
X(Stand,L"站起",L"站起",L"Stand",L"立つ",L"일어서기",L"Debout",L"Aufstehen",L"Levantarse",L"Levantar") \
X(Call,L"凑过来",L"湊過來",L"Come closer",L"こっちに来て",L"이리 와",L"Viens ici",L"Komm her",L"Ven aquí",L"Vem cá") \
X(Return,L"回去工作",L"回去工作",L"Back to work",L"仕事に戻る",L"일하러 가기",L"Au travail",L"Zurück an die Arbeit",L"A trabajar",L"Volte ao trabalho") \
X(MusicDesk,L"音乐台（分析系统声音）",L"音樂台（分析系統聲音）",L"DJ desk (listens to system audio)",L"DJ ブース（システム音声を解析）",L"DJ 데스크 (시스템 소리 분석)",L"Platine DJ (écoute le son du système)",L"DJ-Pult (analysiert den Systemton)",L"Mesa de DJ (analiza el sonido del sistema)",L"Mesa de DJ (analisa o som do sistema)") \
X(MusicMissing,L"音乐台（未找到播放设备）",L"音樂台（找不到播放裝置）",L"DJ desk (no playback device)",L"DJ ブース（再生デバイスなし）",L"DJ 데스크 (재생 장치 없음)",L"Platine DJ (aucun périphérique audio)",L"DJ-Pult (kein Wiedergabegerät)",L"Mesa de DJ (sin dispositivo de audio)",L"Mesa de DJ (sem dispositivo de áudio)") \
X(MusicFailed,L"无法读取系统声音。",L"無法讀取系統聲音。",L"Cannot read the system audio.",L"システム音声を取得できません。",L"시스템 소리를 읽을 수 없습니다.",L"Impossible de lire le son du système.",L"Der Systemton kann nicht gelesen werden.",L"No se puede leer el sonido del sistema.",L"Não foi possível ler o som do sistema.") \
X(SyncStart,L"全局键鼠同步（隐私拍击）",L"全域鍵鼠同步（隱私拍擊）",L"Follow keyboard and mouse (private taps)",L"キーボードとマウスに連動（キーは隠す）",L"키보드·마우스 연동 (키 비공개)",L"Suivre le clavier et la souris (touches masquées)",L"Tastatur und Maus folgen (Tasten verborgen)",L"Seguir teclado y ratón (teclas ocultas)",L"Seguir teclado e mouse (teclas ocultas)") \
X(SyncStop,L"停止全局键鼠同步",L"停止全域鍵鼠同步",L"Stop following keyboard and mouse",L"キーボードとマウスの連動を停止",L"키보드·마우스 연동 중지",L"Ne plus suivre le clavier et la souris",L"Tastatur und Maus nicht mehr folgen",L"Dejar de seguir teclado y ratón",L"Parar de seguir teclado e mouse") \
X(SyncFailed,L"无法启用键鼠同步，已保留模拟工作台。",L"無法啟用鍵鼠同步，已保留模擬工作台。",L"Cannot follow the keyboard and mouse. The simulated desk stays on.",L"キーボードとマウスに連動できません。シミュレーションを続けます。",L"키보드·마우스 연동을 켤 수 없어 모의 작업을 계속합니다.",L"Impossible de suivre le clavier et la souris. La simulation continue.",L"Tastatur und Maus können nicht verfolgt werden. Die Simulation läuft weiter.",L"No se puede seguir el teclado y el ratón. Continúa la simulación.",L"Não foi possível seguir teclado e mouse. A simulação continua.") \
X(ShowKeys,L"显示键位和键名（仅本次同步）",L"顯示鍵位和鍵名（僅本次同步）",L"Show the keys I press (this sync only)",L"押したキーを表示（今回の連動のみ）",L"누른 키 표시 (이번 연동만)",L"Afficher les touches frappées (cette fois)",L"Gedrückte Tasten anzeigen (nur dieses Mal)",L"Mostrar las teclas pulsadas (solo esta vez)",L"Mostrar as teclas pressionadas (só desta vez)") \
X(ShowKeysConsent,L"键名和落点可能暴露输入内容。密码框检测可能失效。\n请在输入敏感信息前停止同步。是否显示键位和键名？",L"鍵名和落點可能暴露輸入內容。密碼框偵測可能失效。\n請在輸入敏感資訊前停止同步。是否顯示鍵位和鍵名？",L"Key names and paw positions can reveal what you type. Password fields may not always be detected.\nStop following before you type anything sensitive. Show the keys?",L"キー名と前足の位置から入力内容が分かることがあります。パスワード欄を検出できない場合もあります。\n機密情報を入力する前に連動を停止してください。キーを表示しますか？",L"키 이름과 앞발 위치로 입력 내용이 드러날 수 있습니다. 비밀번호 칸을 감지하지 못할 수도 있습니다.\n민감한 정보를 입력하기 전에 연동을 중지하세요. 키를 표시할까요?",L"Le nom des touches et la position des pattes peuvent révéler ce que vous tapez. Un champ de mot de passe peut ne pas être détecté.\nArrêtez le suivi avant toute saisie sensible. Afficher les touches ?",L"Tastennamen und Pfotenposition können verraten, was Sie tippen. Passwortfelder werden eventuell nicht erkannt.\nBeenden Sie das Folgen vor vertraulichen Eingaben. Tasten anzeigen?",L"Los nombres de las teclas y la posición de las patas pueden revelar lo que escribe. Puede que no se detecte un campo de contraseña.\nDetenga el seguimiento antes de escribir algo confidencial. ¿Mostrar las teclas?",L"O nome das teclas e a posição das patas podem revelar o que você digita. Um campo de senha pode não ser detectado.\nPare de seguir antes de digitar algo sigiloso. Mostrar as teclas?") \
X(DemoTyping,L"模拟敲键",L"模擬敲鍵",L"Pretend to type",L"入力のまね",L"타자 흉내",L"Faire semblant de taper",L"Tippen vorspielen",L"Fingir que escribe",L"Fingir que digita") \
X(DemoResume,L"继续演示",L"繼續示範",L"Resume",L"再開",L"계속",L"Reprendre",L"Fortsetzen",L"Reanudar",L"Continuar") \
X(DemoPause,L"暂停演示",L"暫停示範",L"Pause",L"一時停止",L"일시 정지",L"Pause",L"Pause",L"Pausar",L"Pausar") \
X(Spin,L"自动旋转",L"自動旋轉",L"Rotate",L"自動回転",L"자동 회전",L"Rotation automatique",L"Automatisch drehen",L"Girar",L"Girar") \
X(ViewFront,L"正面",L"正面",L"Front",L"正面",L"앞",L"Face",L"Vorne",L"Frente",L"Frente") \
X(ViewQuarter,L"斜侧面",L"斜側面",L"Three-quarter",L"斜め",L"비스듬히",L"Trois quarts",L"Schräg",L"Tres cuartos",L"Três quartos") \
X(ViewSide,L"侧面",L"側面",L"Side",L"横",L"옆",L"Profil",L"Seite",L"Perfil",L"Perfil") \
X(ViewBack,L"背面",L"背面",L"Back",L"後ろ",L"뒤",L"Dos",L"Hinten",L"Espalda",L"Costas") \
X(ClickThrough,L"鼠标穿透",L"滑鼠穿透",L"Click-through",L"クリックを透過",L"클릭 통과",L"Laisser passer les clics",L"Klicks durchlassen",L"Dejar pasar los clics",L"Cliques atravessam") \
X(ResetPlace,L"恢复位置和交互",L"恢復位置和互動",L"Reset position and clicks",L"位置とクリックを元に戻す",L"위치와 클릭 초기화",L"Rétablir la position et les clics",L"Position und Klicks zurücksetzen",L"Restablecer posición y clics",L"Redefinir posição e cliques") \
X(GpuAuto,L"自动 · 优先独显",L"自動 · 優先獨立顯卡",L"Automatic · dedicated GPU first",L"自動・専用 GPU を優先",L"자동 · 외장 GPU 우선",L"Automatique · GPU dédié d’abord",L"Automatisch · dedizierte GPU zuerst",L"Automático · GPU dedicada primero",L"Automático · GPU dedicada primeiro") \
X(GpuFast,L"优先独显",L"優先獨立顯卡",L"Prefer dedicated GPU",L"専用 GPU を優先",L"외장 GPU 우선",L"Préférer le GPU dédié",L"Dedizierte GPU bevorzugen",L"Preferir GPU dedicada",L"Preferir GPU dedicada") \
X(GpuLow,L"优先核显",L"優先內建顯示",L"Prefer integrated GPU",L"内蔵 GPU を優先",L"내장 GPU 우선",L"Préférer le GPU intégré",L"Integrierte GPU bevorzugen",L"Preferir GPU integrada",L"Preferir GPU integrada") \
X(GpuSystem,L"系统顺序",L"系統順序",L"System order",L"システムの順序",L"시스템 순서",L"Ordre du système",L"Systemreihenfolge",L"Orden del sistema",L"Ordem do sistema") \
X(GpuSaver,L"自动模式下用电池时优先核显",L"自動模式下使用電池時優先內建顯示",L"Automatic: integrated GPU on battery",L"自動時、バッテリー駆動なら内蔵 GPU",L"자동: 배터리 사용 시 내장 GPU",L"Automatique : GPU intégré sur batterie",L"Automatisch: im Akkubetrieb integrierte GPU",L"Automático: GPU integrada con batería",L"Automático: GPU integrada na bateria") \
X(StatsStart,L"开始帧间隔统计",L"開始影格間隔統計",L"Measure frame times",L"フレーム間隔を計測",L"프레임 간격 측정",L"Mesurer les images",L"Bildzeiten messen",L"Medir los fotogramas",L"Medir os quadros") \
X(StatsRestart,L"重新开始帧间隔统计",L"重新開始影格間隔統計",L"Restart frame time measurement",L"フレーム間隔の計測をやり直す",L"프레임 간격 다시 측정",L"Recommencer la mesure",L"Messung neu starten",L"Reiniciar la medición",L"Reiniciar a medição") \
X(StatsShow,L"停止并查看统计",L"停止並檢視統計",L"Stop and show results",L"停止して結果を表示",L"중지하고 결과 보기",L"Arrêter et afficher les résultats",L"Beenden und Ergebnis anzeigen",L"Detener y ver resultados",L"Parar e ver resultados") \
X(Quit,L"退出",L"結束",L"Quit",L"終了",L"종료",L"Quitter",L"Beenden",L"Salir",L"Sair") \
/* Statistics */ \
X(StatsTitle,L"主机呈现统计",L"主機呈現統計",L"Presentation statistics",L"表示の統計",L"표시 통계",L"Statistiques d’affichage",L"Anzeigestatistik",L"Estadísticas de presentación",L"Estatísticas de exibição") \
X(StatsSummary,L"%u 个呈现间隔 · %d%%",L"%u 個呈現間隔 · %d%%",L"%u frame intervals · %d%%",L"フレーム間隔 %u 件 · %d%%",L"프레임 간격 %u개 · %d%%",L"%u intervalles · %d %%",L"%u Bildabstände · %d %%",L"%u intervalos · %d %%",L"%u intervalos · %d%%") \
X(StatsSlow,L"超过 33.3 ms 的比例 %.2f%%",L"超過 33.3 ms 的比例 %.2f%%",L"Over 33.3 ms: %.2f%%",L"33.3 ms 超 %.2f%%",L"33.3 ms 초과 %.2f%%",L"Au-delà de 33,3 ms : %.2f %%",L"Über 33,3 ms: %.2f %%",L"Más de 33,3 ms: %.2f %%",L"Acima de 33,3 ms: %.2f%%") \
X(StatsIdle,L"待机 %u 帧，未计入上述间隔",L"待機 %u 影格，未計入上述間隔",L"%u idle frames, not counted above",L"待機 %u フレーム（上記に含まず）",L"대기 %u프레임 (위 수치에서 제외)",L"%u images au repos, non comptées",L"%u Ruhebilder, oben nicht gezählt",L"%u fotogramas en reposo, no contados",L"%u quadros em repouso, não contados") \
X(StatsGesture,L"识别 %u · 接收 %u",L"辨識 %u · 接收 %u",L"recognised %u · accepted %u",L"認識 %u・受付 %u",L"인식 %u · 수락 %u",L"reconnus %u · acceptés %u",L"erkannt %u · angenommen %u",L"reconocidos %u · aceptados %u",L"reconhecidos %u · aceitos %u") \
X(StatsCandidate,L"候选至确认最长 %u ms",L"候選至確認最長 %u ms",L"longest confirmation %u ms",L"確定まで最長 %u ms",L"확정까지 최장 %u ms",L"confirmation max. %u ms",L"längste Bestätigung %u ms",L"confirmación máx. %u ms",L"confirmação máx. %u ms") \
X(StatsSample,L"末帧采样至确认最长 %u ms",L"末影格取樣至確認最長 %u ms",L"Longest sample to confirmation %u ms",L"最終サンプルから確定まで最長 %u ms",L"마지막 샘플에서 확정까지 최장 %u ms",L"Échantillon à confirmation, max. %u ms",L"Letztes Bild bis Bestätigung, max. %u ms",L"De muestra a confirmación, máx. %u ms",L"Da amostra à confirmação, máx. %u ms") \
X(StatsPresent,L"确认至 Present 最长 %.2f ms",L"確認至 Present 最長 %.2f ms",L"confirmation to Present %.2f ms at most",L"確定から Present まで最長 %.2f ms",L"확정에서 Present까지 최장 %.2f ms",L"confirmation à Present, max. %.2f ms",L"Bestätigung bis Present, max. %.2f ms",L"de confirmación a Present, máx. %.2f ms",L"da confirmação ao Present, máx. %.2f ms") \
X(GpuRestored,L"原设备恢复",L"原裝置恢復",L"same device restored",L"元のデバイスで復帰",L"기존 장치로 복구",L"même appareil rétabli",L"gleiches Gerät wiederhergestellt",L"mismo dispositivo restaurado",L"mesmo dispositivo restaurado") \
X(GpuSwitched,L"切换设备恢复",L"切換裝置恢復",L"moved to another device",L"別のデバイスに切り替え",L"다른 장치로 전환",L"passé à un autre appareil",L"auf anderes Gerät gewechselt",L"cambiado a otro dispositivo",L"trocado para outro dispositivo") \
X(GpuFallback,L"建卡或呈现失败后回退",L"建立或呈現失敗後回退",L"fell back after a device error",L"デバイスエラー後に代替",L"장치 오류 후 대체",L"repli après une erreur",L"Ausweichgerät nach Fehler",L"alternativa tras un error",L"alternativa após erro") \
X(GpuMissing,L"未发现首选类型",L"找不到偏好的類型",L"preferred type not found",L"優先の種類が見つかりません",L"선호 유형 없음",L"type préféré introuvable",L"bevorzugter Typ fehlt",L"tipo preferido no encontrado",L"tipo preferido não encontrado") \
/* Errors */ \
X(SaveFailed,L"无法保存设置。本次运行中的后续修改也不会保存。",L"無法儲存設定。本次執行中的後續修改也不會儲存。",L"Cannot save the settings. Later changes in this session will not be saved either.",L"設定を保存できません。今回の以降の変更も保存されません。",L"설정을 저장할 수 없습니다. 이번 실행의 이후 변경도 저장되지 않습니다.",L"Impossible d’enregistrer les réglages. Les prochains changements de cette session ne le seront pas non plus.",L"Die Einstellungen können nicht gespeichert werden. Auch spätere Änderungen dieser Sitzung gehen verloren.",L"No se pueden guardar los ajustes. Los cambios posteriores de esta sesión tampoco se guardarán.",L"Não foi possível salvar as configurações. As próximas mudanças desta sessão também não serão salvas.") \
X(LoadFailed,L"无法读取设置或版本不兼容。已使用默认值，本次运行不会覆盖原文件。",L"無法讀取設定或版本不相容。已使用預設值，本次執行不會覆寫原檔案。",L"The settings cannot be read or come from another version. Defaults are in use and the file will not be overwritten in this session.",L"設定を読み込めないか、対応していない版です。既定値を使用し、今回は元のファイルを上書きしません。",L"설정을 읽을 수 없거나 버전이 맞지 않습니다. 기본값을 사용하며 이번 실행에서는 원본 파일을 덮어쓰지 않습니다.",L"Réglages illisibles ou d’une autre version. Les valeurs par défaut sont utilisées et le fichier ne sera pas remplacé pendant cette session.",L"Die Einstellungen sind nicht lesbar oder stammen aus einer anderen Version. Es gelten Standardwerte, die Datei wird in dieser Sitzung nicht überschrieben.",L"No se pueden leer los ajustes o son de otra versión. Se usan los valores predeterminados y no se sobrescribirá el archivo en esta sesión.",L"As configurações não puderam ser lidas ou são de outra versão. Os padrões estão em uso e o arquivo não será substituído nesta sessão.") \
X(FullscreenFailed,L"无法启用全屏检测。",L"無法啟用全螢幕偵測。",L"Cannot watch for full-screen apps.",L"全画面表示を検出できません。",L"전체 화면 감지를 켤 수 없습니다.",L"Impossible de détecter le plein écran.",L"Vollbild kann nicht erkannt werden.",L"No se puede detectar la pantalla completa.",L"Não foi possível detectar tela cheia.") \
X(LockWatchFailed,L"无法监听锁屏通知，已暂停自主行为。请重新进入工作台再试。",L"無法監聽鎖定通知，已暫停自主行為。請重新進入工作台再試。",L"Cannot detect the lock screen, so the cat will not act on its own. Open the 3D desk again to retry.",L"画面ロックを検出できないため、自発的な行動を停止しました。3D デスクを開き直してください。",L"화면 잠금을 감지할 수 없어 자율 행동을 멈췄습니다. 3D 책상을 다시 열어 주세요.",L"Verrouillage non détectable : le chat n’agira pas seul. Rouvrez le bureau 3D pour réessayer.",L"Die Bildschirmsperre ist nicht erkennbar, daher handelt die Katze nicht von selbst. Öffnen Sie den 3D-Schreibtisch erneut.",L"No se puede detectar el bloqueo de pantalla, así que el gato no actuará solo. Vuelva a abrir el escritorio 3D.",L"Não foi possível detectar o bloqueio de tela, então o gato não agirá sozinho. Abra a mesa 3D de novo.") \
X(ModelFailed,L"3D 初始化失败，已返回 2D 工作台。",L"3D 初始化失敗，已返回 2D 工作台。",L"3D could not start. Back to the 2D desk.",L"3D を開始できないため、2D デスクに戻りました。",L"3D를 시작할 수 없어 2D 책상으로 돌아왔습니다.",L"La 3D n’a pas pu démarrer. Retour au bureau 2D.",L"3D konnte nicht gestartet werden. Zurück zum 2D-Schreibtisch.",L"No se pudo iniciar el 3D. Se vuelve al escritorio 2D.",L"Não foi possível iniciar o 3D. De volta à mesa 2D.") \
X(DeviceFailed,L"无法创建或恢复透明图形设备 (0x%08X)。请检查显卡驱动。",L"無法建立或恢復透明圖形裝置 (0x%08X)。請檢查顯示卡驅動程式。",L"Cannot create or restore the graphics device (0x%08X). Check the graphics driver.",L"グラフィックスデバイスを作成または復元できません (0x%08X)。ドライバーを確認してください。",L"그래픽 장치를 만들거나 복구할 수 없습니다 (0x%08X). 그래픽 드라이버를 확인하세요.",L"Impossible de créer ou rétablir le périphérique graphique (0x%08X). Vérifiez le pilote.",L"Das Grafikgerät kann nicht erstellt oder wiederhergestellt werden (0x%08X). Prüfen Sie den Grafiktreiber.",L"No se puede crear o restaurar el dispositivo gráfico (0x%08X). Compruebe el controlador.",L"Não foi possível criar ou restaurar o dispositivo gráfico (0x%08X). Verifique o driver.") \
/* Sounds */ \
X(SoundOn,L"键鼠音效 · 已开启",L"鍵鼠音效 · 已開啟",L"Keyboard and mouse sounds · on",L"キーとマウスの音・オン",L"키보드·마우스 소리 · 켜짐",L"Sons clavier et souris · activés",L"Tastatur- und Mausklänge · an",L"Sonidos de teclado y ratón · activados",L"Sons de teclado e mouse · ligados") \
X(SoundOff,L"键鼠音效 · 已关闭",L"鍵鼠音效 · 已關閉",L"Keyboard and mouse sounds · off",L"キーとマウスの音・オフ",L"키보드·마우스 소리 · 꺼짐",L"Sons clavier et souris · désactivés",L"Tastatur- und Mausklänge · aus",L"Sonidos de teclado y ratón · desactivados",L"Sons de teclado e mouse · desligados") \
X(SoundToggle,L"同步时播放音效",L"同步時播放音效",L"Play sounds while following",L"連動中に音を鳴らす",L"연동 중 소리 재생",L"Jouer les sons pendant le suivi",L"Beim Folgen Klänge abspielen",L"Reproducir sonidos al seguir",L"Tocar sons ao seguir") \
X(ToneMenu,L"键盘音色",L"鍵盤音色",L"Keyboard sound",L"キーの音色",L"키보드 음색",L"Son du clavier",L"Tastaturklang",L"Sonido del teclado",L"Som do teclado") \
X(ToneClassic,L"经典",L"經典",L"Classic",L"クラシック",L"클래식",L"Classique",L"Klassisch",L"Clásico",L"Clássico") \
X(ToneSoft,L"柔和",L"柔和",L"Soft",L"ソフト",L"부드럽게",L"Doux",L"Weich",L"Suave",L"Suave") \
X(ToneCrisp,L"清脆",L"清脆",L"Crisp",L"クリスプ",L"또렷하게",L"Net",L"Knackig",L"Nítido",L"Nítido") \
X(KeyVolume,L"键盘音量",L"鍵盤音量",L"Keyboard volume",L"キーの音量",L"키보드 음량",L"Volume du clavier",L"Tastaturlautstärke",L"Volumen del teclado",L"Volume do teclado") \
X(MouseVolume,L"鼠标音量",L"滑鼠音量",L"Mouse volume",L"マウスの音量",L"마우스 음량",L"Volume de la souris",L"Mauslautstärke",L"Volumen del ratón",L"Volume do mouse") \
X(Mute,L"静音",L"靜音",L"Mute",L"ミュート",L"음소거",L"Muet",L"Stumm",L"Silencio",L"Mudo") \
X(HearKey,L"试听敲键",L"試聽敲鍵",L"Preview key",L"キーの音を試聴",L"키 소리 듣기",L"Écouter une touche",L"Taste anhören",L"Probar tecla",L"Ouvir tecla") \
X(HearClick,L"试听点击",L"試聽點擊",L"Preview click",L"クリック音を試聴",L"클릭 소리 듣기",L"Écouter un clic",L"Klick anhören",L"Probar clic",L"Ouvir clique") \
X(HearWheel,L"试听滚轮",L"試聽滾輪",L"Preview wheel",L"ホイール音を試聴",L"휠 소리 듣기",L"Écouter la molette",L"Mausrad anhören",L"Probar rueda",L"Ouvir roda") \
/* Autonomy */ \
X(Autonomy,L"自主行为",L"自主行為",L"Independence",L"自発的な行動",L"자율 행동",L"Autonomie",L"Eigenleben",L"Autonomía",L"Autonomia") \
X(AutonomyOn,L"开启自主行为",L"開啟自主行為",L"Act on its own",L"自由に行動させる",L"스스로 행동하기",L"Agir librement",L"Selbstständig handeln",L"Actuar por su cuenta",L"Agir por conta própria") \
X(AutonomyApproach,L"允许主动靠近",L"允許主動靠近",L"May come closer",L"自分から近づいてもよい",L"먼저 다가오기 허용",L"Peut s’approcher",L"Darf näher kommen",L"Puede acercarse",L"Pode se aproximar") \
X(AutonomyQuiet,L"安静模式",L"安靜模式",L"Quiet mode",L"おとなしいモード",L"조용한 모드",L"Mode calme",L"Ruhiger Modus",L"Modo tranquilo",L"Modo tranquilo") \
X(ActivityLow,L"活动频率 · 低",L"活動頻率 · 低",L"Activity · low",L"活動の頻度・低",L"활동 빈도 · 낮음",L"Activité · faible",L"Aktivität · niedrig",L"Actividad · baja",L"Atividade · baixa") \
X(ActivityNormal,L"活动频率 · 正常",L"活動頻率 · 正常",L"Activity · normal",L"活動の頻度・標準",L"활동 빈도 · 보통",L"Activité · normale",L"Aktivität · normal",L"Actividad · normal",L"Atividade · normal") \
X(ActivityHigh,L"活动频率 · 高",L"活動頻率 · 高",L"Activity · high",L"活動の頻度・高",L"활동 빈도 · 높음",L"Activité · élevée",L"Aktivität · hoch",L"Actividad · alta",L"Atividade · alta") \
/* Cats */ \
X(Cats,L"小猫",L"小貓",L"Cats",L"猫",L"고양이",L"Chats",L"Katzen",L"Gatos",L"Gatos") \
X(CatNow,L"现在换班",L"現在換班",L"Take over now",L"今すぐ交代",L"지금 교대",L"Prendre la relève",L"Jetzt ablösen",L"Relevar ahora",L"Assumir agora") \
X(CatJoin,L"参与定时换班",L"參與定時換班",L"Include in timed shifts",L"定時交代に参加",L"정기 교대에 포함",L"Inclure dans la rotation",L"In den Schichtplan aufnehmen",L"Incluir en los turnos",L"Incluir nos turnos") \
X(MoveUp,L"上移",L"上移",L"Move up",L"上へ",L"위로",L"Monter",L"Nach oben",L"Subir",L"Mover para cima") \
X(MoveDown,L"下移",L"下移",L"Move down",L"下へ",L"아래로",L"Descendre",L"Nach unten",L"Bajar",L"Mover para baixo") \
X(RenameItem,L"改名…",L"改名…",L"Rename…",L"名前を変更…",L"이름 바꾸기…",L"Renommer…",L"Umbenennen…",L"Cambiar nombre…",L"Renomear…") \
X(RenameTitle,L"改名",L"改名",L"Rename",L"名前を変更",L"이름 바꾸기",L"Renommer",L"Umbenennen",L"Cambiar nombre",L"Renomear") \
X(HearCat,L"试听叫声",L"試聽叫聲",L"Preview meow",L"鳴き声を試聴",L"울음소리 듣기",L"Écouter le miaulement",L"Miauen anhören",L"Probar maullido",L"Ouvir miado") \
X(Shifts,L"定时换班",L"定時換班",L"Timed shifts",L"定時交代",L"정기 교대",L"Rotation automatique",L"Schichtwechsel",L"Turnos automáticos",L"Turnos automáticos") \
X(Off,L"关闭",L"關閉",L"Off",L"オフ",L"끄기",L"Désactivé",L"Aus",L"Desactivado",L"Desligado") \
X(Every15,L"每 15 分钟",L"每 15 分鐘",L"Every 15 minutes",L"15 分ごと",L"15분마다",L"Toutes les 15 minutes",L"Alle 15 Minuten",L"Cada 15 minutos",L"A cada 15 minutos") \
X(Every30,L"每 30 分钟",L"每 30 分鐘",L"Every 30 minutes",L"30 分ごと",L"30분마다",L"Toutes les 30 minutes",L"Alle 30 Minuten",L"Cada 30 minutos",L"A cada 30 minutos") \
X(Every60,L"每小时",L"每小時",L"Every hour",L"1 時間ごと",L"1시간마다",L"Toutes les heures",L"Jede Stunde",L"Cada hora",L"A cada hora") \
X(Every120,L"每两小时",L"每兩小時",L"Every two hours",L"2 時間ごと",L"2시간마다",L"Toutes les deux heures",L"Alle zwei Stunden",L"Cada dos horas",L"A cada duas horas") \
X(ShiftAnimation,L"交接动画",L"交接動畫",L"Handover animation",L"交代アニメーション",L"교대 애니메이션",L"Animation de relève",L"Ablösung animieren",L"Animación de relevo",L"Animação da troca") \
X(CatVolume,L"猫叫音量",L"貓叫音量",L"Cat volume",L"猫の声の音量",L"고양이 음량",L"Volume du chat",L"Katzenlautstärke",L"Volumen del gato",L"Volume do gato") \
X(Ok,L"确定",L"確定",L"OK",L"OK",L"확인",L"OK",L"OK",L"Aceptar",L"OK") \
X(Cancel,L"取消",L"取消",L"Cancel",L"キャンセル",L"취소",L"Annuler",L"Abbrechen",L"Cancelar",L"Cancelar") \
/* Breeds, in the order of npr::breeds */ \
X(BreedTuxedo,L"奶牛猫",L"賓士貓",L"Tuxedo",L"ハチワレ",L"턱시도",L"Tuxedo",L"Tuxedo-Katze",L"Esmoquin",L"Frajola") \
X(BreedBlack,L"黑猫",L"黑貓",L"Black cat",L"黒猫",L"검은 고양이",L"Chat noir",L"Schwarze Katze",L"Gato negro",L"Gato preto") \
X(BreedSiamese,L"暹罗猫",L"暹羅貓",L"Siamese",L"シャム",L"샴",L"Siamois",L"Siamkatze",L"Siamés",L"Siamês") \
X(BreedOrange,L"橘白猫",L"橘白貓",L"Orange and white",L"茶トラ白",L"치즈 고양이",L"Roux et blanc",L"Orange-weiß",L"Naranja y blanco",L"Laranja e branco") \
X(BreedWhite,L"白猫",L"白貓",L"White cat",L"白猫",L"흰 고양이",L"Chat blanc",L"Weiße Katze",L"Gato blanco",L"Gato branco") \
X(BreedRagdoll,L"布偶猫",L"布偶貓",L"Ragdoll",L"ラグドール",L"랙돌",L"Ragdoll",L"Ragdoll",L"Ragdoll",L"Ragdoll") \
X(BreedDragonLi,L"狸花猫",L"狸花貓",L"Dragon Li",L"ドラゴン・リー",L"드래곤 리",L"Dragon Li",L"Dragon Li",L"Dragon Li",L"Dragon Li") \
X(BreedCalico,L"三花猫",L"三花貓",L"Calico",L"三毛猫",L"삼색 고양이",L"Calico",L"Glückskatze",L"Calicó",L"Cálico") \
X(BreedBengal,L"豹猫",L"豹貓",L"Bengal",L"ベンガル",L"벵갈",L"Bengal",L"Bengalkatze",L"Bengalí",L"Bengal") \
X(BreedBlue,L"蓝猫",L"藍貓",L"British Shorthair",L"ブリティッシュショートヘア",L"브리티시 쇼트헤어",L"British Shorthair",L"Britisch Kurzhaar",L"Británico de pelo corto",L"British Shorthair") \
X(BreedBlueWhite,L"蓝白猫",L"藍白貓",L"Blue and white",L"グレー白",L"회색 흰 고양이",L"Bleu et blanc",L"Blau-weiß",L"Azul y blanco",L"Azul e branco") \
X(PetTuxedo,L"凑凑",L"湊湊",L"Coco",L"ココ",L"코코",L"Coco",L"Coco",L"Coco",L"Coco") \
/* Full screen */ \
X(FullscreenAll,L"全屏隐藏并静音 · 所有应用",L"全螢幕隱藏並靜音 · 所有應用程式",L"Hide in full screen · all apps",L"全画面時に非表示・すべてのアプリ",L"전체 화면에서 숨기기 · 모든 앱",L"Masquer en plein écran · toutes les applis",L"Bei Vollbild ausblenden · alle Apps",L"Ocultar en pantalla completa · todas",L"Ocultar em tela cheia · todos os apps") \
X(FullscreenSome,L"全屏隐藏并静音 · 指定应用",L"全螢幕隱藏並靜音 · 指定應用程式",L"Hide in full screen · chosen apps",L"全画面時に非表示・指定アプリ",L"전체 화면에서 숨기기 · 지정 앱",L"Masquer en plein écran · applis choisies",L"Bei Vollbild ausblenden · gewählte Apps",L"Ocultar en pantalla completa · elegidas",L"Ocultar em tela cheia · apps escolhidos") \
X(FullscreenOff,L"全屏隐藏并静音 · 已关闭",L"全螢幕隱藏並靜音 · 已關閉",L"Hide in full screen · off",L"全画面時に非表示・オフ",L"전체 화면에서 숨기기 · 꺼짐",L"Masquer en plein écran · désactivé",L"Bei Vollbild ausblenden · aus",L"Ocultar en pantalla completa · desactivado",L"Ocultar em tela cheia · desligado") \
X(ScopeAll,L"本屏所有应用",L"本螢幕所有應用程式",L"All apps on this display",L"この画面のすべてのアプリ",L"이 화면의 모든 앱",L"Toutes les applis de cet écran",L"Alle Apps auf diesem Bildschirm",L"Todas las aplicaciones de esta pantalla",L"Todos os apps desta tela") \
X(ScopeSome,L"本屏指定应用",L"本螢幕指定應用程式",L"Chosen apps on this display",L"この画面の指定アプリ",L"이 화면의 지정 앱",L"Applis choisies de cet écran",L"Gewählte Apps auf diesem Bildschirm",L"Aplicaciones elegidas de esta pantalla",L"Apps escolhidos desta tela") \
X(AppAdd,L"添加程序并启用指定应用…",L"新增程式並啟用指定應用程式…",L"Add an app and use the chosen list…",L"アプリを追加して指定アプリに切り替え…",L"앱을 추가하고 지정 앱 사용…",L"Ajouter une appli et utiliser la liste…",L"App hinzufügen und Liste verwenden…",L"Añadir una aplicación y usar la lista…",L"Adicionar app e usar a lista…") \
X(AppRemoveHint,L"点击路径移除程序",L"點擊路徑移除程式",L"Click a path to remove it",L"パスをクリックして削除",L"경로를 클릭하면 제거",L"Cliquez sur un chemin pour le retirer",L"Pfad anklicken zum Entfernen",L"Haga clic en una ruta para quitarla",L"Clique em um caminho para remover") \
X(AppPickTitle,L"选择全屏时隐藏小猫的程序",L"選擇全螢幕時隱藏小貓的程式",L"Choose an app that hides the cat in full screen",L"全画面時に猫を隠すアプリを選択",L"전체 화면에서 고양이를 숨길 앱 선택",L"Choisir une appli qui masque le chat en plein écran",L"App wählen, die die Katze im Vollbild ausblendet",L"Elija una aplicación que oculte al gato en pantalla completa",L"Escolha um app que oculta o gato em tela cheia") \
X(AppPickFilter,L"应用程序",L"應用程式",L"Applications",L"アプリケーション",L"응용 프로그램",L"Applications",L"Anwendungen",L"Aplicaciones",L"Aplicativos") \
X(AppPickFailed,L"无法打开程序选择窗口。",L"無法開啟程式選擇視窗。",L"Cannot open the file picker.",L"ファイル選択画面を開けません。",L"파일 선택 창을 열 수 없습니다.",L"Impossible d’ouvrir le sélecteur de fichiers.",L"Die Dateiauswahl kann nicht geöffnet werden.",L"No se puede abrir el selector de archivos.",L"Não foi possível abrir o seletor de arquivos.") \
X(AppInvalid,L"请选择有效的 .exe 文件。",L"請選擇有效的 .exe 檔案。",L"Choose a valid .exe file.",L"有効な .exe ファイルを選択してください。",L"올바른 .exe 파일을 선택하세요.",L"Choisissez un fichier .exe valide.",L"Wählen Sie eine gültige .exe-Datei.",L"Elija un archivo .exe válido.",L"Escolha um arquivo .exe válido.") \
/* Desktop integration */ \
X(LanguageMenu,L"语言",L"語言",L"Language",L"言語",L"언어",L"Langue",L"Sprache",L"Idioma",L"Idioma") \
X(FollowSystem,L"跟随系统",L"跟隨系統",L"Follow system",L"システムに合わせる",L"시스템 설정 따르기",L"Suivre le système",L"Wie das System",L"Seguir el sistema",L"Seguir o sistema") \
X(Keyboard,L"键盘布局",L"鍵盤配置",L"Keyboard layout",L"キーボード配列",L"키보드 배열",L"Disposition du clavier",L"Tastaturlayout",L"Distribución del teclado",L"Layout do teclado") \
X(FollowInput,L"跟随当前输入法",L"跟隨目前輸入法",L"Follow input language",L"入力言語に合わせる",L"입력 언어 따르기",L"Suivre la langue de saisie",L"Wie die Eingabesprache",L"Seguir el idioma de entrada",L"Seguir o idioma de entrada") \
X(StandardAnsi,L"美式 ANSI",L"美式 ANSI",L"US (ANSI)",L"US 配列 (ANSI)",L"미국식 (ANSI)",L"Américain (ANSI)",L"US (ANSI)",L"Estadounidense (ANSI)",L"Americano (ANSI)") \
X(StandardIso,L"欧式 ISO",L"歐式 ISO",L"European (ISO)",L"欧州配列 (ISO)",L"유럽식 (ISO)",L"Européen (ISO)",L"Europäisch (ISO)",L"Europeo (ISO)",L"Europeu (ISO)") \
X(StandardJis,L"日式 JIS",L"日式 JIS",L"Japanese (JIS)",L"日本語配列 (JIS)",L"일본식 (JIS)",L"Japonais (JIS)",L"Japanisch (JIS)",L"Japonés (JIS)",L"Japonês (JIS)") \
X(SizeCompact,L"60%",L"60%",L"60%",L"60%",L"60%",L"60 %",L"60 %",L"60 %",L"60%") \
X(SizeTenkeyless,L"无数字区",L"無數字區",L"No number pad",L"テンキーなし",L"숫자 패드 없음",L"Sans pavé numérique",L"Ohne Ziffernblock",L"Sin teclado numérico",L"Sem teclado numérico") \
X(SizeFull,L"全尺寸",L"全尺寸",L"Full size",L"フルサイズ",L"풀사이즈",L"Complet",L"Volle Größe",L"Completo",L"Completo") \
X(Display,L"显示器",L"顯示器",L"Display",L"ディスプレイ",L"디스플레이",L"Écran",L"Bildschirm",L"Pantalla",L"Tela") \
X(DisplayPrimary,L"主显示器",L"主顯示器",L"main",L"メイン",L"주 화면",L"principal",L"Hauptbildschirm",L"principal",L"principal") \
X(Streaming,L"直播采集",L"直播擷取",L"Streaming",L"配信",L"방송",L"Diffusion",L"Streaming",L"Transmisión",L"Transmissão") \
X(StreamClear,L"透明背景",L"透明背景",L"Transparent background",L"透明な背景",L"투명 배경",L"Fond transparent",L"Transparenter Hintergrund",L"Fondo transparente",L"Fundo transparente") \
X(StreamGreen,L"绿幕背景",L"綠幕背景",L"Green screen",L"グリーンバック",L"그린 스크린",L"Fond vert",L"Greenscreen",L"Pantalla verde",L"Fundo verde") \
X(ThemeLabel,L"主题",L"主題",L"Theme",L"テーマ",L"테마",L"Thème",L"Design",L"Tema",L"Tema") \
X(ThemeLight,L"浅色",L"淺色",L"Light",L"ライト",L"밝게",L"Clair",L"Hell",L"Claro",L"Claro") \
X(ThemeDark,L"深色",L"深色",L"Dark",L"ダーク",L"어둡게",L"Sombre",L"Dunkel",L"Oscuro",L"Escuro") \
X(StartWithWindows,L"开机启动",L"開機啟動",L"Start with Windows",L"Windows 起動時に開始",L"Windows 시작 시 실행",L"Lancer avec Windows",L"Mit Windows starten",L"Iniciar con Windows",L"Iniciar com o Windows") \
X(StartupFailed,L"无法更改开机启动。",L"無法變更開機啟動。",L"Cannot change the startup setting.",L"自動起動の設定を変更できません。",L"시작 프로그램 설정을 바꿀 수 없습니다.",L"Impossible de modifier le lancement automatique.",L"Der Autostart kann nicht geändert werden.",L"No se puede cambiar el inicio automático.",L"Não foi possível mudar a inicialização automática.") \
/* Settings panel */ \
X(SettingsItem,L"设置…",L"設定…",L"Settings…",L"設定…",L"설정…",L"Réglages…",L"Einstellungen…",L"Ajustes…",L"Configurações…") \
X(SettingsTitle,L"设置",L"設定",L"Settings",L"設定",L"설정",L"Réglages",L"Einstellungen",L"Ajustes",L"Configurações") \
X(SettingsFailed,L"无法打开设置窗口。",L"無法開啟設定視窗。",L"Cannot open the settings window.",L"設定ウィンドウを開けません。",L"설정 창을 열 수 없습니다.",L"Impossible d’ouvrir la fenêtre des réglages.",L"Das Einstellungsfenster kann nicht geöffnet werden.",L"No se puede abrir la ventana de ajustes.",L"Não foi possível abrir a janela de configurações.") \
X(PageDesk,L"工作台",L"工作台",L"Desk",L"デスク",L"책상",L"Bureau",L"Schreibtisch",L"Escritorio",L"Mesa") \
X(PageGestures,L"手势",L"手勢",L"Gestures",L"ジェスチャー",L"손짓",L"Gestes",L"Gesten",L"Gestos",L"Gestos") \
X(PageSound,L"声音",L"聲音",L"Sound",L"サウンド",L"소리",L"Son",L"Ton",L"Sonido",L"Som") \
X(PageDisplay,L"显示",L"顯示",L"Display",L"表示",L"표시",L"Affichage",L"Anzeige",L"Pantalla",L"Exibição") \
X(PageGeneral,L"通用",L"一般",L"General",L"一般",L"일반",L"Général",L"Allgemein",L"General",L"Geral") \
X(SyncLabel,L"全局键鼠同步",L"全域鍵鼠同步",L"Follow keyboard and mouse",L"キーボードとマウスに連動",L"키보드·마우스 연동",L"Suivre le clavier et la souris",L"Tastatur und Maus folgen",L"Seguir el teclado y el ratón",L"Seguir teclado e mouse") \
X(CameraLabel,L"摄像头",L"攝影機",L"Camera",L"カメラ",L"카메라",L"Caméra",L"Kamera",L"Cámara",L"Câmera") \
X(ActivityLabel,L"活动频率",L"活動頻率",L"Activity",L"活動の頻度",L"활동 빈도",L"Activité",L"Aktivität",L"Actividad",L"Atividade") \
X(SizeLabel,L"小猫大小",L"小貓大小",L"Cat size",L"猫の大きさ",L"고양이 크기",L"Taille du chat",L"Katzengröße",L"Tamaño del gato",L"Tamanho do gato") \
X(KeyboardSizeLabel,L"键盘大小",L"鍵盤大小",L"Keyboard size",L"キーボードの大きさ",L"키보드 크기",L"Taille du clavier",L"Tastaturgröße",L"Tamaño del teclado",L"Tamanho do teclado") \
X(FullscreenLabel,L"全屏隐藏并静音",L"全螢幕隱藏並靜音",L"Hide and mute in full screen",L"全画面時に非表示・消音",L"전체 화면에서 숨기고 음소거",L"Masquer et couper le son en plein écran",L"Bei Vollbild ausblenden und stummschalten",L"Ocultar y silenciar en pantalla completa",L"Ocultar e silenciar em tela cheia") \
X(AppAddLabel,L"添加程序…",L"新增程式…",L"Add app…",L"アプリを追加…",L"앱 추가…",L"Ajouter une appli…",L"App hinzufügen…",L"Añadir aplicación…",L"Adicionar aplicativo…") \
X(AppRemove,L"移除",L"移除",L"Remove",L"削除",L"제거",L"Retirer",L"Entfernen",L"Quitar",L"Remover") \
X(GpuLabel,L"显卡",L"顯示卡",L"Graphics",L"グラフィックス",L"그래픽",L"Carte graphique",L"Grafik",L"Gráficos",L"Placa de vídeo")

enum class Text {
#define PAW_ID(id,...) id,
    PAW_TEXT(PAW_ID)
#undef PAW_ID
    Count
};
namespace detail {
template<class... Lines> constexpr void complete(const Lines*...) {
    static_assert(sizeof...(Lines)==languageCount,"a line is missing a language");
}
#define PAW_CHECK(id,...) static_assert((complete(__VA_ARGS__),true));
PAW_TEXT(PAW_CHECK)
#undef PAW_CHECK
inline constexpr const wchar_t* lines[][languageCount]={
#define PAW_LINE(id,...) {__VA_ARGS__},
    PAW_TEXT(PAW_LINE)
#undef PAW_LINE
};
// The settings panel looks lines up by name.
inline constexpr const char* names[]={
#define PAW_NAME(id,...) #id,
    PAW_TEXT(PAW_NAME)
#undef PAW_NAME
};
}
#undef PAW_TEXT
static_assert(std::size(detail::lines)==size_t(Text::Count));

inline const wchar_t* line(Text id,Language language) {
    return detail::lines[size_t(id)][int(language)-1];
}
// The language on screen. Never Auto. Only the UI thread reads or sets it.
inline Language spoken=Language::Simplified;
inline const wchar_t* tr(Text id) {return line(id,spoken);}
inline Text operator+(Text id,int offset) {return Text(int(id)+offset);}

// Match a BCP 47 tag such as zh-Hant-TW. English covers everything else.
inline Language matchLanguage(std::wstring_view tag) {
    auto is=[&](std::wstring_view prefix) {
        return tag.substr(0,prefix.size())==prefix && (tag.size()==prefix.size() || tag[prefix.size()]==L'-');
    };
    if(is(L"zh")) {
        for(auto region:{L"Hant",L"TW",L"HK",L"MO"}) if(tag.find(region)!=tag.npos) return Language::Traditional;
        return Language::Simplified;
    }
    if(is(L"ja")) return Language::Japanese;
    if(is(L"ko")) return Language::Korean;
    if(is(L"fr")) return Language::French;
    if(is(L"de")) return Language::German;
    if(is(L"es")) return Language::Spanish;
    if(is(L"pt")) return Language::Portuguese;
    return Language::English;
}
} // namespace paw
