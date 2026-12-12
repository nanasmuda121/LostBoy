using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;

namespace RimbaSunyi
{
    public sealed class RimbaUI
    {
        private readonly RimbaGame g;
        private Font uiFont;
        private Sprite roundedSprite, circleSprite, gradGrillSprite;

        private Canvas canvas;
        private RectTransform safeRoot, camPadRect, hudRect;
        private RectTransform leftCluster, rightCluster, joyContainer, joyKnobRect;
        private RectTransform actBtnRect, jmpBtnRect;
        private GameObject onFootGroup, boatGroup;

        // Screens & Modals
        private GameObject sMenu, sNew, sWorlds, sSettings, sHelp, sPause, sBag, sDeath, sConfirm;
        private Button btnContinue;

        // New world inputs
        private InputField inWorld, inPlayer, inSeed;
        private Button[] diffBtns = new Button[3];
        private int newDiff = 1;
        private bool newDC = true, newWC = true;
        private Button btnNewDC, btnNewWC;

        // Lists / dynamic bodies
        private Transform worldListContent, settingsContent, bagContent;
        private Text bagTabBtnTxt, craftTabBtnTxt;
        private Image bagTabImg, craftTabImg;
        private bool craftTab;
        private int selSlot = -1;
        private bool moveMode;

        // Confirm / AskEat modal
        private Text cfmText;
        private Action cfmYesAction, cfmNoAction;

        // HUD status & feedback
        private RectTransform barHp, barHu, barTh, barSt;
        private Image barStImg;
        private Text txtClk, txtFps, txtFeed;
        private RectTransform clkRect;
        private float feedTimer, dmgAlpha, fpsAccum;
        private int fpsFrames;

        // Overlays
        private Image imgDmg, imgSleep, imgTempVignette;

        // Hotbar & Action buttons
        private readonly Image[] hbBg = new Image[Inventory.Hotbar];
        private readonly Image[] hbIcon = new Image[Inventory.Hotbar];
        private readonly Text[] hbCount = new Text[Inventory.Hotbar];
        private Image imgActIcon, imgSitIcon, imgRunIcon, imgSitBg, imgRunBg;

        // Boat HUD
        private RectTransform whlKnob, thrKnob;
        private Text txtBoatInfo;
        private Image imgAncBg;

        // Fishing & Grilling HUD
        private GameObject fishHudGo, fishPanelGo, grillPanelGo;
        private GameObject btnFishL, btnFishR, btnFishG, btnGrillFlip, btnGrillLift;
        private Text txtFishInfo, txtFishName, txtFishDir, txtFishDist;
        private RectTransform barTension, barFishStam;
        private Image barTensionImg;
        private Text txtGrillName, txtGrillStat;
        private RectTransform grillMarkA, grillMarkB;
        private Image imgGrillFlipBg, imgGrillLiftBg;

        // Colors matching warm wood/gold theme
        private static readonly Color ColBgDark = RM.Hex(0x281307);
        private static readonly Color ColWood = RM.Hex(0x4a220c);
        private static readonly Color ColPanel = RM.Hex(0x6b3415);
        private static readonly Color ColSlot = RM.Hex(0x3a1a09);
        private static readonly Color ColGold = RM.Hex(0xf6cf63);
        private static readonly Color ColAmber = RM.Hex(0xd9893a);
        private static readonly Color ColRed = RM.Hex(0xe2553e);
        private static readonly Color ColGreen = RM.Hex(0x8fcf4a);
        private static readonly Color ColCream = RM.Hex(0xfff7df);

        private Rect lastSafeArea;
        private int lastW, lastH;

        public RimbaUI(RimbaGame game) { g = game; }

        public void BuildAll()
        {
            LoadFontAndSprites();
            EnsureEventSystem();

            GameObject cGo = new GameObject("UICanvas");
            cGo.transform.SetParent(g.transform, false);
            canvas = cGo.AddComponent<Canvas>();
            canvas.renderMode = RenderMode.ScreenSpaceOverlay;
            canvas.sortingOrder = 10;

            CanvasScaler cs = cGo.AddComponent<CanvasScaler>();
            cs.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
            cs.referenceResolution = new Vector2(1280f, 720f);
            cs.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
            cs.matchWidthOrHeight = 0.5f;
            cGo.AddComponent<GraphicRaycaster>();

            // Full-screen Overlays underneath HUD/Menus
            imgTempVignette = MakeOverlay("TempOverlay", cGo.transform, new Color(0, 0, 0, 0), false);
            imgDmg = MakeOverlay("DmgFlash", cGo.transform, new Color(0.85f, 0.1f, 0.1f, 0f), false);
            imgSleep = MakeOverlay("SleepFade", cGo.transform, new Color(0f, 0f, 0f, 0f), false);

            // Camera Drag & Pinch Pad (behind HUD buttons!)
            GameObject camGo = new GameObject("CamPad");
            camGo.transform.SetParent(cGo.transform, false);
            camPadRect = camGo.AddComponent<RectTransform>();
            StretchFull(camPadRect);
            Image camImg = camGo.AddComponent<Image>();
            camImg.color = new Color(0f, 0f, 0f, 0f);
            camGo.AddComponent<CamPadHandler>().Init(g);

            // Safe area container
            GameObject safeGo = new GameObject("SafeArea");
            safeGo.transform.SetParent(cGo.transform, false);
            safeRoot = safeGo.AddComponent<RectTransform>();
            StretchFull(safeRoot);
            ApplySafeArea(true);

            BuildHUD();
            BuildMainMenu();
            BuildNewWorld();
            BuildWorldList();
            BuildSettings();
            BuildHelp();
            BuildPause();
            BuildBagModal();
            BuildDeath();
            BuildConfirmModal();

            ApplyLayoutSettings();
            ShowMainMenu();
        }

        private void LoadFontAndSprites()
        {
            uiFont = Resources.GetBuiltinResource<Font>("LegacyRuntime.ttf");
            if (uiFont == null) uiFont = Resources.GetBuiltinResource<Font>("Arial.ttf");
            if (uiFont == null) uiFont = Font.CreateDynamicFontFromOSFont("sans-serif", 16);

            // 9-sliced rounded box 32x32
            const int s = 32;
            Texture2D rt = new Texture2D(s, s, TextureFormat.RGBA32, false);
            Color32[] rp = new Color32[s * s];
            for (int y = 0; y < s; y++)
            {
                for (int x = 0; x < s; x++)
                {
                    int dx = Mathf.Max(0, 7 - x, x - (s - 8));
                    int dy = Mathf.Max(0, 7 - y, y - (s - 8));
                    float d = Mathf.Sqrt(dx * dx + dy * dy);
                    byte a = (byte)Mathf.RoundToInt(Mathf.Clamp01((8.0f - d) * 1.4f) * 255f);
                    rp[y * s + x] = new Color32(255, 255, 255, a);
                }
            }
            rt.SetPixels32(rp);
            rt.Apply(false, false);
            roundedSprite = Sprite.Create(rt, new Rect(0, 0, s, s), new Vector2(0.5f, 0.5f), 100f, 0, SpriteMeshType.FullRect, new Vector4(10, 10, 10, 10));

            // Circle 64x64
            const int cs = 64;
            Texture2D ct = new Texture2D(cs, cs, TextureFormat.RGBA32, false);
            Color32[] cp = new Color32[cs * cs];
            float cr = cs * 0.5f - 1.5f;
            for (int y = 0; y < cs; y++)
            {
                for (int x = 0; x < cs; x++)
                {
                    float d = Mathf.Sqrt((x - cs * 0.5f + 0.5f) * (x - cs * 0.5f + 0.5f) + (y - cs * 0.5f + 0.5f) * (y - cs * 0.5f + 0.5f));
                    byte a = (byte)Mathf.RoundToInt(Mathf.Clamp01(cr + 1.0f - d) * 255f);
                    cp[y * cs + x] = new Color32(255, 255, 255, a);
                }
            }
            ct.SetPixels32(cp);
            ct.Apply(false, false);
            circleSprite = Sprite.Create(ct, new Rect(0, 0, cs, cs), new Vector2(0.5f, 0.5f), 100f);

            // Grill gradient bar texture (raw -> gold -> green sweet spot -> dark -> burnt)
            const int gw = 128;
            Texture2D gt = new Texture2D(gw, 1, TextureFormat.RGBA32, false);
            gt.wrapMode = TextureWrapMode.Clamp;
            Color32[] gp = new Color32[gw];
            for (int i = 0; i < gw; i++)
            {
                float u = i / (gw - 1f);
                Color col = u < 0.46f ? RM.Hex(0x4a6a8a) :
                            u < 0.65f ? RM.Hex(0xb9902e) :
                            u < 0.81f ? RM.Hex(0x3faa4a) :
                            u < 0.92f ? RM.Hex(0x7a2a12) : RM.Hex(0x1a0a06);
                gp[i] = col;
            }
            gt.SetPixels32(gp);
            gt.Apply(false, false);
            gradGrillSprite = Sprite.Create(gt, new Rect(0, 0, gw, 1), new Vector2(0.5f, 0.5f), 100f);
        }

        private static void EnsureEventSystem()
        {
            if (UnityEngine.Object.FindObjectOfType<EventSystem>() == null)
            {
                GameObject es = new GameObject("EventSystem");
                es.AddComponent<EventSystem>();
                es.AddComponent<StandaloneInputModule>();
            }
        }

        // ---- Screen Visibility -------------------------------------------
        private void HideAllScreens()
        {
            sMenu.SetActive(false); sNew.SetActive(false); sWorlds.SetActive(false);
            sSettings.SetActive(false); sHelp.SetActive(false); sPause.SetActive(false);
            sBag.SetActive(false); sDeath.SetActive(false); sConfirm.SetActive(false);
        }

        public void ShowMainMenu()
        {
            HideAllScreens();
            hudRect.gameObject.SetActive(false);
            RefreshWorldContinueBtn();
            sMenu.SetActive(true);
        }

        public void ShowGame()
        {
            HideAllScreens();
            hudRect.gameObject.SetActive(true);
            Refresh();
        }

        public void ShowDeath()
        {
            HideAllScreens();
            sDeath.SetActive(true);
        }

        public void ShowFeed(string msg)
        {
            if (txtFeed == null) return;
            txtFeed.text = msg;
            txtFeed.gameObject.SetActive(true);
            feedTimer = 3.2f;
        }

        public void FlashDamage()
        {
            dmgAlpha = 0.55f;
        }

        public void AskEat(string itemName, Action yes, Action no)
        {
            g.Busy = true;
            cfmText.text = "Makan " + itemName + "?";
            cfmYesAction = () => { g.Busy = false; yes?.Invoke(); };
            cfmNoAction = () => { g.Busy = false; no?.Invoke(); };
            sConfirm.SetActive(true);
        }

        private void AskConfirm(string msg, Action yes)
        {
            cfmText.text = msg;
            cfmYesAction = yes;
            cfmNoAction = null;
            sConfirm.SetActive(true);
        }

        // ---- HUD ---------------------------------------------------------
        private void BuildHUD()
        {
            GameObject hudGo = new GameObject("HUD");
            hudGo.transform.SetParent(safeRoot, false);
            hudRect = hudGo.AddComponent<RectTransform>();
            StretchFull(hudRect);

            // Top-left status bars
            RectTransform bars = MakePanel(hudRect, new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(0f, 1f),
                new Vector2(14f, -12f), new Vector2(215f, 108f), new Color(ColBgDark.r, ColBgDark.g, ColBgDark.b, 0.72f), ColGold);
            barHp = MakeStatBar(bars, "heart", -16f, RM.Hex(0xe8434f));
            barHu = MakeStatBar(bars, "matang", -41f, ColAmber);
            barTh = MakeStatBar(bars, "drop", -66f, RM.Hex(0x4aa3f0));
            barSt = MakeStatBar(bars, "bolt", -91f, RM.Hex(0x7ad06a));
            barStImg = barSt.GetComponent<Image>();

            // FPS Counter
            txtFps = MakeText(hudRect, "60 FPS", 13, TextAnchor.MiddleLeft, ColGold);
            SetRect(txtFps.rectTransform, new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(16f, -128f), new Vector2(110f, 22f));

            // Top-center Clock & Weather pill
            clkRect = MakePanel(hudRect, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f),
                new Vector2(0f, -12f), new Vector2(360f, 34f), new Color(ColBgDark.r, ColBgDark.g, ColBgDark.b, 0.78f), ColGold);
            txtClk = MakeText(clkRect, "Hari 1  06:00  Cerah  36.6°C", 14, TextAnchor.MiddleCenter, ColCream);
            StretchFull(txtClk.rectTransform);
            txtClk.supportRichText = true;

            Button clkToggle = MakeBtn(hudRect, "", ColPanel, ColCream, 12, () =>
            {
                g.Settings.clk = !g.Settings.clk;
                g.ApplyAndSaveSettings();
            });
            SetRect(clkToggle.GetComponent<RectTransform>(), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(204f, -14f), new Vector2(30f, 30f));
            Text ctTxt = clkToggle.GetComponentInChildren<Text>();
            ctTxt.text = "⏱"; ctTxt.fontSize = 14;

            // Feed toast
            txtFeed = MakeText(hudRect, "", 16, TextAnchor.MiddleCenter, ColGold);
            SetRect(txtFeed.rectTransform, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0f, -54f), new Vector2(540f, 32f));
            Outline feedOut = txtFeed.gameObject.AddComponent<Outline>();
            feedOut.effectColor = Color.black;
            feedOut.effectDistance = new Vector2(1.5f, -1.5f);
            txtFeed.gameObject.SetActive(false);

            // Top-right utility buttons (Bag, Craft, Pause)
            RectTransform utilRow = MakeContainer(hudRect, "UtilRow");
            SetRect(utilRow, new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(-14f, -12f), new Vector2(174f, 52f));
            MakeIconBtn(utilRow, "bag", ColPanel, new Vector2(-120f, 0f), new Vector2(50f, 50f), () => OpenBag(false));
            MakeIconBtn(utilRow, "kapak", ColAmber, new Vector2(-60f, 0f), new Vector2(50f, 50f), () => OpenBag(true));
            MakeIconBtn(utilRow, "gear", ColWood, new Vector2(0f, 0f), new Vector2(50f, 50f), () => { if (!g.Busy) { g.Busy = true; sPause.SetActive(true); } });

            // Bottom Hotbar (8 slots)
            RectTransform hbPanel = MakePanel(hudRect, new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f),
                new Vector2(0f, 14f), new Vector2(440f, 58f), new Color(ColBgDark.r, ColBgDark.g, ColBgDark.b, 0.85f), ColGold);
            for (int i = 0; i < Inventory.Hotbar; i++)
            {
                int idx = i;
                GameObject sGo = new GameObject("HB_" + i);
                sGo.transform.SetParent(hbPanel, false);
                RectTransform sr = sGo.AddComponent<RectTransform>();
                SetRect(sr, new Vector2(0f, 0.5f), new Vector2(0f, 0.5f), new Vector2(0f, 0.5f), new Vector2(10f + i * 53f, 0f), new Vector2(48f, 48f));
                Image bg = sGo.AddComponent<Image>();
                bg.sprite = roundedSprite; bg.type = Image.Type.Sliced; bg.color = ColSlot;
                hbBg[i] = bg;

                GameObject icGo = new GameObject("Icon");
                icGo.transform.SetParent(sGo.transform, false);
                RectTransform ir = icGo.AddComponent<RectTransform>();
                StretchFull(ir, 6f);
                Image ic = icGo.AddComponent<Image>();
                ic.preserveAspect = true; ic.enabled = false;
                hbIcon[i] = ic;

                Text cnt = MakeText(sGo.transform, "", 13, TextAnchor.LowerRight, ColCream);
                StretchFull(cnt.rectTransform, 3f);
                cnt.gameObject.AddComponent<Outline>().effectColor = Color.black;
                hbCount[i] = cnt;

                Button sb = sGo.AddComponent<Button>();
                sb.targetGraphic = bg;
                sb.onClick.AddListener(() =>
                {
                    if (g.Busy) return;
                    g.Sfx("ui");
                    if (!g.Inv.slots[idx].empty) g.Inv.held = (g.Inv.held == idx) ? -1 : idx;
                    g.Inv.dirty = true;
                });
            }

            // Left & Right Control Clusters (swappable via Settings.left)
            leftCluster = MakeContainer(hudRect, "LeftControls");
            SetRect(leftCluster, new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(18f, 18f), new Vector2(210f, 210f));

            rightCluster = MakeContainer(hudRect, "RightControls");
            SetRect(rightCluster, new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-18f, 18f), new Vector2(230f, 230f));

            // Virtual Joystick in LeftCluster
            joyContainer = MakePanel(leftCluster, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(132f, 132f), new Color(1f, 1f, 1f, 0.18f), ColGold, true);
            GameObject knGo = new GameObject("Knob");
            knGo.transform.SetParent(joyContainer, false);
            joyKnobRect = knGo.AddComponent<RectTransform>();
            SetRect(joyKnobRect, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), Vector2.zero, new Vector2(54f, 54f));
            Image knImg = knGo.AddComponent<Image>();
            knImg.sprite = circleSprite; knImg.color = new Color(ColGold.r, ColGold.g, ColGold.b, 0.85f);
            joyContainer.gameObject.AddComponent<JoystickHandler>().Init(g, joyContainer, joyKnobRect);

            // On-Foot Action / Jump / Run / Sit in RightCluster
            onFootGroup = MakeContainer(rightCluster, "OnFootGroup").gameObject;
            StretchFull(onFootGroup.GetComponent<RectTransform>());

            GameObject actGo = MakeCircleButton(onFootGroup.transform, "ActBtn", ColRed, new Vector2(-16f, 20f), new Vector2(96f, 96f), out imgActIcon, "hand");
            actBtnRect = actGo.GetComponent<RectTransform>();
            actBtnRect.anchorMin = actBtnRect.anchorMax = actBtnRect.pivot = new Vector2(1f, 0f);
            actBtnRect.anchoredPosition = new Vector2(-16f, 20f);
            actGo.AddComponent<HoldDragLookHandler>().Init(g, actBtnRect, true);

            GameObject jmpGo = MakeCircleButton(onFootGroup.transform, "JmpBtn", ColPanel, new Vector2(-126f, 20f), new Vector2(72f, 72f), out _, "up");
            jmpBtnRect = jmpGo.GetComponent<RectTransform>();
            jmpBtnRect.anchorMin = jmpBtnRect.anchorMax = jmpBtnRect.pivot = new Vector2(1f, 0f);
            jmpBtnRect.anchoredPosition = new Vector2(-126f, 20f);
            jmpGo.AddComponent<HoldDragLookHandler>().Init(g, jmpBtnRect, false);

            GameObject runGo = MakeCircleButton(onFootGroup.transform, "RunBtn", ColWood, new Vector2(-16f, 130f), new Vector2(58f, 58f), out imgRunIcon, "run");
            RectTransform runR = runGo.GetComponent<RectTransform>();
            runR.anchorMin = runR.anchorMax = runR.pivot = new Vector2(1f, 0f); runR.anchoredPosition = new Vector2(-16f, 130f);
            imgRunBg = runGo.GetComponent<Image>();
            runGo.AddComponent<PointerDownBtn>().onDown = () => { g.Sfx("ui"); g.ToggleRun(); };

            GameObject sitGo = MakeCircleButton(onFootGroup.transform, "SitBtn", ColWood, new Vector2(-86f, 118f), new Vector2(58f, 58f), out imgSitIcon, "sit");
            RectTransform sitR = sitGo.GetComponent<RectTransform>();
            sitR.anchorMin = sitR.anchorMax = sitR.pivot = new Vector2(1f, 0f); sitR.anchoredPosition = new Vector2(-86f, 118f);
            imgSitBg = sitGo.GetComponent<Image>();
            sitGo.AddComponent<PointerDownBtn>().onDown = () => { g.Sfx("ui"); g.SetSit(!g.Player.s.sit); };

            // Boat Controls Group (in HUD, shown only when aboard Boat)
            boatGroup = MakeContainer(hudRect, "BoatControls").gameObject;
            StretchFull(boatGroup.GetComponent<RectTransform>());
            BuildBoatHUD();
            boatGroup.SetActive(false);

            // Fishing & Grilling HUD
            BuildFishingAndGrillHUD();
        }

        private void BuildBoatHUD()
        {
            // Steering Wheel (bottom-left)
            RectTransform whlBox = MakePanel(boatGroup.transform, new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(0f, 0f),
                new Vector2(28f, 26f), new Vector2(138f, 138f), new Color(ColWood.r, ColWood.g, ColWood.b, 0.8f), ColGold, true);
            whlKnob = MakePanel(whlBox, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(114f, 114f), new Color(0.7f, 0.45f, 0.22f, 0.95f), ColCream, true);
            MakeText(whlKnob, "KEMUDI", 13, TextAnchor.MiddleCenter, ColCream);
            whlBox.gameObject.AddComponent<WheelDragHandler>().Init(g, whlBox);

            // Throttle Lever (bottom-right)
            RectTransform thrTrack = MakePanel(boatGroup.transform, new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f),
                new Vector2(-28f, 24f), new Vector2(68f, 178f), new Color(ColBgDark.r, ColBgDark.g, ColBgDark.b, 0.85f), ColGold);
            thrKnob = MakePanel(thrTrack, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(58f, 34f), ColAmber, ColCream);
            MakeText(thrKnob, "GAS", 12, TextAnchor.MiddleCenter, ColBgDark);
            thrTrack.gameObject.AddComponent<ThrottleDragHandler>().Init(g, thrTrack);

            txtBoatInfo = MakeText(boatGroup.transform, "Netral · 0 kt", 15, TextAnchor.MiddleRight, ColGold);
            SetRect(txtBoatInfo.rectTransform, new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-108f, 165f), new Vector2(190f, 28f));

            Button anc = MakeBtn(boatGroup.transform, "Jangkar", ColPanel, ColCream, 14, () => g.ToggleAnchor());
            SetRect(anc.GetComponent<RectTransform>(), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-110f, 118f), new Vector2(110f, 40f));
            imgAncBg = anc.GetComponent<Image>();

            Button horn = MakeBtn(boatGroup.transform, "Klakson", ColAmber, ColBgDark, 14, () => g.Horn());
            SetRect(horn.GetComponent<RectTransform>(), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-110f, 72f), new Vector2(110f, 40f));

            Button exitB = MakeBtn(boatGroup.transform, "Turun", ColRed, ColCream, 14, () => g.Dismount());
            SetRect(exitB.GetComponent<RectTransform>(), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-110f, 26f), new Vector2(110f, 40f));
        }

        private void BuildFishingAndGrillHUD()
        {
            fishHudGo = MakeContainer(hudRect, "FishGrillHud").gameObject;
            StretchFull(fishHudGo.GetComponent<RectTransform>());

            // Fishing Info pill
            RectTransform fi = MakePanel(fishHudGo.transform, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f),
                new Vector2(0f, -90f), new Vector2(360f, 34f), new Color(0.05f, 0.1f, 0.16f, 0.78f), ColGold);
            txtFishInfo = MakeText(fi, "", 14, TextAnchor.MiddleCenter, ColCream);
            StretchFull(txtFishInfo.rectTransform);
            txtFishInfo.transform.parent.gameObject.SetActive(false);

            // Fight panel
            fishPanelGo = MakePanel(fishHudGo.transform, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f),
                new Vector2(0f, -132f), new Vector2(360f, 108f), new Color(0.05f, 0.1f, 0.16f, 0.82f), ColGold).gameObject;
            txtFishName = MakeText(fishPanelGo.transform, "Ikan", 14, TextAnchor.MiddleLeft, ColGold);
            SetRect(txtFishName.rectTransform, new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(0.5f, 1f), new Vector2(0f, -6f), new Vector2(-20f, 22f));

            barTension = MakeSimpleBar(fishPanelGo.transform, -34f, 14f, RM.Hex(0x4aa3f0), true);
            barTensionImg = barTension.GetComponent<Image>();
            barFishStam = MakeSimpleBar(fishPanelGo.transform, -58f, 10f, RM.Hex(0xf2993a), false);

            txtFishDir = MakeText(fishPanelGo.transform, "GULUNG!", 13, TextAnchor.MiddleLeft, ColCream);
            SetRect(txtFishDir.rectTransform, new Vector2(0f, 0f), new Vector2(0.65f, 0f), new Vector2(0.5f, 0f), new Vector2(0f, 8f), new Vector2(-14f, 24f));
            txtFishDist = MakeText(fishPanelGo.transform, "0m", 13, TextAnchor.MiddleRight, ColCream);
            SetRect(txtFishDist.rectTransform, new Vector2(0.65f, 0f), new Vector2(1f, 0f), new Vector2(0.5f, 0f), new Vector2(0f, 8f), new Vector2(-14f, 24f));
            fishPanelGo.SetActive(false);

            btnFishL = MakeCircleHoldBtn(fishHudGo.transform, "◀", RM.Hex(0x2c6fb0), new Vector2(28f, 34f), new Vector2(82f, 82f), true,
                v => g.leftHeld = v);
            btnFishR = MakeCircleHoldBtn(fishHudGo.transform, "▶", RM.Hex(0x2c6fb0), new Vector2(124f, 34f), new Vector2(82f, 82f), true,
                v => g.rightHeld = v);
            btnFishG = MakeCircleHoldBtn(fishHudGo.transform, "GULUNG", RM.Hex(0x2f9a4a), new Vector2(-28f, 34f), new Vector2(106f, 106f), false,
                v => g.reelHeld = v);
            btnFishL.SetActive(false); btnFishR.SetActive(false); btnFishG.SetActive(false);

            // Grill panel
            grillPanelGo = MakePanel(fishHudGo.transform, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f),
                new Vector2(0f, -124f), new Vector2(360f, 118f), new Color(0.12f, 0.06f, 0.03f, 0.88f), ColGold).gameObject;
            txtGrillName = MakeText(grillPanelGo.transform, "Bakar Ikan", 15, TextAnchor.MiddleCenter, ColGold);
            SetRect(txtGrillName.rectTransform, new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(0.5f, 1f), new Vector2(0f, -6f), new Vector2(-16f, 24f));
            grillMarkA = MakeGrillBar(grillPanelGo.transform, "Sisi Bawah (api)", -36f);
            grillMarkB = MakeGrillBar(grillPanelGo.transform, "Sisi Atas", -68f);
            txtGrillStat = MakeText(grillPanelGo.transform, "", 13, TextAnchor.MiddleCenter, ColCream);
            SetRect(txtGrillStat.rectTransform, new Vector2(0f, 0f), new Vector2(1f, 0f), new Vector2(0.5f, 0f), new Vector2(0f, 6f), new Vector2(-16f, 24f));
            grillPanelGo.SetActive(false);

            btnGrillFlip = MakeBtn(fishHudGo.transform, "BALIK", ColAmber, ColCream, 16, () => g.Fishing.Flip()).gameObject;
            SetRect(btnGrillFlip.GetComponent<RectTransform>(), new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(30f, 36f), new Vector2(104f, 68f));
            imgGrillFlipBg = btnGrillFlip.GetComponent<Image>();

            btnGrillLift = MakeBtn(fishHudGo.transform, "ANGKAT", ColGreen, ColBgDark, 16, () => g.Fishing.Lift()).gameObject;
            SetRect(btnGrillLift.GetComponent<RectTransform>(), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-30f, 36f), new Vector2(114f, 68f));
            imgGrillLiftBg = btnGrillLift.GetComponent<Image>();
            btnGrillFlip.SetActive(false); btnGrillLift.SetActive(false);
        }

        // ---- Screens -----------------------------------------------------
        private void BuildMainMenu()
        {
            sMenu = MakeModalBackdrop("MainMenu", safeRoot, new Color(0.05f, 0.03f, 0.02f, 0.45f));
            RectTransform card = MakePanel(sMenu.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(380f, 430f), ColWood, ColGold);

            RectTransform hdr = MakePanel(card, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f),
                new Vector2(0f, -14f), new Vector2(340f, 76f), ColRed, ColGold);
            Text ttl = MakeText(hdr, "LOSTBOY", 34, TextAnchor.MiddleCenter, ColCream);
            SetRect(ttl.rectTransform, new Vector2(0f, 0.35f), new Vector2(1f, 1f), new Vector2(0.5f, 0.5f), Vector2.zero, Vector2.zero);
            Text sub = MakeText(hdr, "Boy · Bertahan Hidup & Berlayar", 13, TextAnchor.MiddleCenter, ColGold);
            SetRect(sub.rectTransform, new Vector2(0f, 0f), new Vector2(1f, 0.38f), new Vector2(0.5f, 0.5f), Vector2.zero, Vector2.zero);

            btnContinue = MakeBtn(card, "Lanjutkan Terakhir", ColGreen, ColBgDark, 17, () =>
            {
                WorldList wl = SaveSystem.LoadIndex();
                wl.worlds.Sort((a, b) => b.t.CompareTo(a.t));
                if (wl.worlds.Count > 0) { sMenu.SetActive(false); g.ContinueWorld(wl.worlds[0].id); }
            });
            SetRect(btnContinue.GetComponent<RectTransform>(), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0f, -108f), new Vector2(310f, 46f));

            AddMenuBtn(card, "Dunia Baru", ColAmber, -164f, () => { sMenu.SetActive(false); sNew.SetActive(true); });
            AddMenuBtn(card, "Daftar Dunia", ColPanel, -220f, () => { RefreshWorldList(); sMenu.SetActive(false); sWorlds.SetActive(true); });
            AddMenuBtn(card, "Pengaturan", ColPanel, -276f, () => { RebuildSettingsRows(); sMenu.SetActive(false); sSettings.SetActive(true); });
            AddMenuBtn(card, "Cara Main", ColPanel, -332f, () => { sMenu.SetActive(false); sHelp.SetActive(true); });
            AddMenuBtn(card, "Keluar", ColRed, -384f, () => Application.Quit());
        }

        private void AddMenuBtn(Transform p, string label, Color col, float y, Action click)
        {
            Button b = MakeBtn(p, label, col, ColCream, 16, click);
            SetRect(b.GetComponent<RectTransform>(), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0f, y), new Vector2(310f, 44f));
        }

        private void BuildNewWorld()
        {
            sNew = MakeModalBackdrop("NewWorld", safeRoot, new Color(0f, 0f, 0f, 0.6f));
            RectTransform card = MakePanel(sNew.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(440f, 440f), ColWood, ColGold);
            MakeHeader(card, "DUNIA BARU LOSTBOY", () => { sNew.SetActive(false); sMenu.SetActive(true); });

            inWorld = MakeLabeledInput(card, "Nama Dunia:", "Dunia Baru", -68f);
            inPlayer = MakeLabeledInput(card, "Nama Karakter:", "Boy", -114f);

            MakeRowLabel(card, "Kesulitan:", -162f);
            string[] diffs = { "Mudah", "Normal", "Sulit" };
            for (int i = 0; i < 3; i++)
            {
                int d = i;
                diffBtns[i] = MakeBtn(card, diffs[i], i == 1 ? ColGreen : ColPanel, ColCream, 14, () => { newDiff = d; UpdateNewWorldToggles(); });
                SetRect(diffBtns[i].GetComponent<RectTransform>(), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f),
                    new Vector2(-24f + i * 74f, -158f), new Vector2(68f, 34f));
            }

            MakeRowLabel(card, "Siang/Malam:", -210f);
            btnNewDC = MakeBtn(card, "Aktif", ColGreen, ColBgDark, 14, () => { newDC = !newDC; UpdateNewWorldToggles(); });
            SetRect(btnNewDC.GetComponent<RectTransform>(), new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(-24f, -206f), new Vector2(120f, 34f));

            MakeRowLabel(card, "Perubahan Cuaca:", -254f);
            btnNewWC = MakeBtn(card, "Aktif", ColGreen, ColBgDark, 14, () => { newWC = !newWC; UpdateNewWorldToggles(); });
            SetRect(btnNewWC.GetComponent<RectTransform>(), new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(-24f, -250f), new Vector2(120f, 34f));

            inSeed = MakeLabeledInput(card, "Seed (opsional):", "", -302f);

            Button go = MakeBtn(card, "Mulai Main", ColGreen, ColBgDark, 17, () =>
            {
                sNew.SetActive(false);
                g.StartNewWorld(inWorld.text, string.IsNullOrEmpty(inPlayer.text) ? "Boy" : inPlayer.text, newDiff, newDC, newWC, inSeed.text);
            });
            SetRect(go.GetComponent<RectTransform>(), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0f, 18f), new Vector2(240f, 46f));
        }

        private void UpdateNewWorldToggles()
        {
            for (int i = 0; i < 3; i++) diffBtns[i].GetComponent<Image>().color = (newDiff == i) ? ColGreen : ColPanel;
            btnNewDC.GetComponent<Image>().color = newDC ? ColGreen : ColPanel;
            btnNewDC.GetComponentInChildren<Text>().text = newDC ? "Aktif" : "Mati";
            btnNewWC.GetComponent<Image>().color = newWC ? ColGreen : ColPanel;
            btnNewWC.GetComponentInChildren<Text>().text = newWC ? "Aktif" : "Mati";
        }

        private void BuildWorldList()
        {
            sWorlds = MakeModalBackdrop("WorldList", safeRoot, new Color(0f, 0f, 0f, 0.6f));
            RectTransform card = MakePanel(sWorlds.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(520f, 460f), ColWood, ColGold);
            MakeHeader(card, "DAFTAR DUNIA", () => { sWorlds.SetActive(false); sMenu.SetActive(true); });
            worldListContent = MakeScrollArea(card, 56f, 64f);

            Button newB = MakeBtn(card, "+ Buat Dunia Baru", ColGreen, ColBgDark, 16, () => { sWorlds.SetActive(false); sNew.SetActive(true); });
            SetRect(newB.GetComponent<RectTransform>(), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0f, 14f), new Vector2(230f, 42f));
        }

        private void RefreshWorldContinueBtn()
        {
            if (btnContinue == null) return;
            WorldList wl = SaveSystem.LoadIndex();
            bool has = wl != null && wl.worlds.Count > 0;
            btnContinue.interactable = has;
            btnContinue.GetComponent<Image>().color = has ? ColGreen : ColSlot;
        }

        private void RefreshWorldList()
        {
            for (int i = worldListContent.childCount - 1; i >= 0; i--) UnityEngine.Object.Destroy(worldListContent.GetChild(i).gameObject);
            WorldList wl = SaveSystem.LoadIndex();
            wl.worlds.Sort((a, b) => b.t.CompareTo(a.t));
            if (wl.worlds.Count == 0)
            {
                Text empty = MakeText(worldListContent, "Belum ada dunia tersimpan.", 15, TextAnchor.MiddleCenter, ColCream);
                empty.rectTransform.sizeDelta = new Vector2(460f, 50f);
                return;
            }
            string[] diffs = { "Mudah", "Normal", "Sulit" };
            foreach (WorldEntry w in wl.worlds)
            {
                WorldEntry item = w;
                RectTransform row = MakeRowBox(worldListContent, 64f, ColSlot);
                string dName = (item.D >= 0 && item.D < 3) ? diffs[item.D] : "Normal";
                Text info = MakeText(row, "<color=#ffd77a><b>" + item.name + "</b></color>\nHari " + item.day + " · " + dName + " · " + (string.IsNullOrEmpty(item.n) ? "Boy" : item.n),
                    13, TextAnchor.MiddleLeft, ColCream);
                info.supportRichText = true;
                SetRect(info.rectTransform, new Vector2(0f, 0f), new Vector2(1f, 1f), new Vector2(0f, 0.5f), new Vector2(12f, 0f), new Vector2(-180f, 0f));

                Button play = MakeBtn(row, "Main", ColGreen, ColBgDark, 14, () => { sWorlds.SetActive(false); g.ContinueWorld(item.id); });
                SetRect(play.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-84f, 0f), new Vector2(72f, 38f));

                Button del = MakeBtn(row, "Hapus", ColRed, ColCream, 14, () =>
                {
                    AskConfirm("Hapus dunia \"" + item.name + "\"? Tidak bisa dikembalikan.", () =>
                    {
                        g.DeleteWorld(item.id);
                        RefreshWorldList();
                        RefreshWorldContinueBtn();
                    });
                });
                SetRect(del.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-8f, 0f), new Vector2(70f, 38f));
            }
        }

        private void BuildSettings()
        {
            sSettings = MakeModalBackdrop("SettingsModal", safeRoot, new Color(0f, 0f, 0f, 0.6f));
            RectTransform card = MakePanel(sSettings.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(540f, 500f), ColWood, ColGold);
            MakeHeader(card, "PENGATURAN LOSTBOY", () =>
            {
                sSettings.SetActive(false);
                if (!g.Started) sMenu.SetActive(true);
            });
            settingsContent = MakeScrollArea(card, 56f, 62f);

            Button delAll = MakeBtn(card, "Hapus Semua Dunia", ColRed, ColCream, 14, () =>
            {
                AskConfirm("Hapus SEMUA dunia tersimpan? Pengaturan tetap aman.", () =>
                {
                    WorldList wl = SaveSystem.LoadIndex();
                    foreach (WorldEntry w in wl.worlds) SaveSystem.DeleteWorld(w.id);
                    if (g.Started) { sSettings.SetActive(false); g.Started = false; g.Busy = true; ShowMainMenu(); }
                    else RefreshWorldContinueBtn();
                });
            });
            SetRect(delAll.GetComponent<RectTransform>(), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0f, 12f), new Vector2(220f, 40f));
        }

        private void RebuildSettingsRows()
        {
            for (int i = settingsContent.childCount - 1; i >= 0; i--) UnityEngine.Object.Destroy(settingsContent.GetChild(i).gameObject);
            SettingsData S = g.Settings;
            AddSettingSection("— SUARA —");
            AddSettingToggle("Musik", S.music, v => { S.music = v; g.ApplyAndSaveSettings(); });
            AddSettingToggle("Efek Suara", S.sfx, v => { S.sfx = v; g.ApplyAndSaveSettings(); });
            AddSettingSlider("Volume", S.vol, 0f, 1f, v => { S.vol = v; g.ApplyAndSaveSettings(); });
            AddSettingToggle("Getaran", S.vib, v => { S.vib = v; g.ApplyAndSaveSettings(); });

            AddSettingSection("— GRAFIK —");
            AddSettingChoice("Kualitas Grafik", new[] { "Rendah", "Sedang", "Tinggi", "Ultra Realistis" }, Mathf.RoundToInt(S.gfx),
                v => { S.gfx = v; g.ApplyAndSaveSettings(); });
            AddSettingNote("Tinggi: bayangan & air berkilau. Ultra: daun bergoyang angin & bayangan halus. Butuh HP kencang.");
            AddSettingSlider("Resolusi", S.res, 0.5f, 1f, v => { S.res = v; g.ApplyAndSaveSettings(); });
            AddSettingChoice("Jarak Pandang", new[] { "Dekat", "Normal", "Jauh" }, Mathf.RoundToInt(S.view),
                v => { S.view = v; g.ApplyAndSaveSettings(); });
            AddSettingToggle("Awan", S.cloud, v => { S.cloud = v; g.ApplyAndSaveSettings(); });
            AddSettingSlider("Kegelapan Malam", S.dark, 0.4f, 1f, v => { S.dark = v; g.ApplyAndSaveSettings(); });
            AddSettingToggle("Tampilkan FPS", S.fps, v => { S.fps = v; g.ApplyAndSaveSettings(); });

            AddSettingSection("— KONTROL —");
            AddSettingToggle("Mode Kidal", S.left, v => { S.left = v; g.ApplyAndSaveSettings(); });
            AddSettingSlider("Ukuran Joystick", S.joy, 0.7f, 1.5f, v => { S.joy = v; g.ApplyAndSaveSettings(); });
            AddSettingSlider("Kepekaan Kamera", S.sens, 0.5f, 2f, v => { S.sens = v; g.ApplyAndSaveSettings(); });
            AddSettingChoice("Zoom Kamera", new[] { "Jauh", "Normal", "Dekat" }, Mathf.RoundToInt(S.zoom),
                v => { S.zoom = v; g.ApplyAndSaveSettings(); });

            AddSettingSection("— UMUM —");
            AddSettingToggle("Simpan Otomatis", S.auto, v => { S.auto = v; g.ApplyAndSaveSettings(); });
            AddSettingToggle("Tampilkan Jam & Cuaca", S.clk, v => { S.clk = v; g.ApplyAndSaveSettings(); });
        }

        private void BuildHelp()
        {
            sHelp = MakeModalBackdrop("HelpModal", safeRoot, new Color(0f, 0f, 0f, 0.6f));
            RectTransform card = MakePanel(sHelp.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(540f, 470f), ColWood, ColGold);
            MakeHeader(card, "CARA MAIN LOSTBOY", () =>
            {
                sHelp.SetActive(false);
                if (!g.Started) sMenu.SetActive(true);
            });
            Transform body = MakeScrollArea(card, 56f, 20f);
            string txt =
                "<color=#ffd77a><b>KONTROL DASAR</b></color>\n" +
                "• Gerakkan <b>Boy</b> memakai joystick di kiri layar.\n" +
                "• Geser area layar kosong untuk memutar kamera, cubit dua jari untuk zoom.\n" +
                "• Tekan/tahan tombol <b>Aksi</b> untuk menebang pohon, menambang batu, memetik beri, atau memukul.\n" +
                "• Aktifkan tombol <b>Lari</b> untuk berlari cepat; <b>Duduk</b> untuk memulihkan tenaga lebih cepat.\n\n" +
                "<color=#ffd77a><b>BERTAHAN HIDUP & TIDUR</b></color>\n" +
                "• Jaga bar Darah, Lapar, Haus, Tenaga, serta Suhu tubuh.\n" +
                "• Kumpulkan kayu, batu, dan serat lewat menu <b>Tas / Buat</b> untuk membuat kapak, beliung, pedang, obor, api unggun, tenda, gelas, dan kapal.\n" +
                "• Letakkan <b>Api Unggun</b> agar Boy tetap hangat saat malam/hujan dan untuk memanggang ikan hasil pancingan.\n" +
                "• Gunakan <b>Tenda</b> pada malam hari untuk tidur hingga pagi dan menyimpan titik spawn.\n\n" +
                "<color=#ffd77a><b>MEMANCING & KAPAL</b></color>\n" +
                "• Pegang pancing menghadap perairan dalam lalu tekan <b>Aksi</b> untuk melempar kail. Tekan <b>Aksi</b> cepat saat muncul tanda SAMBAR!\n" +
                "• Saat ikan melawan, tahan tombol <b>◀ / ▶</b> berlawanan arah lari ikan agar tali tidak putus, lalu tahan <b>GULUNG</b>.\n" +
                "• Pegang ikan dekat api unggun untuk memanggang: perhatikan indikator kedua sisi lalu klik <b>BALIK</b> & <b>ANGKAT</b>.\n" +
                "• Buat <b>Kapal Nelayan</b> dan letakkan di air dalam, lalu naiki untuk berlayar mengendalikan kemudi & gas.";
            Text ht = MakeText(body, txt, 14, TextAnchor.UpperLeft, ColCream);
            ht.supportRichText = true;
            ContentSizeFitter csf = ht.gameObject.AddComponent<ContentSizeFitter>();
            csf.verticalFit = ContentSizeFitter.FitMode.PreferredSize;
            ht.rectTransform.sizeDelta = new Vector2(480f, 0f);
        }

        private void BuildPause()
        {
            sPause = MakeModalBackdrop("PauseModal", safeRoot, new Color(0f, 0f, 0f, 0.6f));
            RectTransform card = MakePanel(sPause.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(360f, 400f), ColWood, ColGold);
            MakeHeader(card, "JEDA · LOSTBOY", () => { sPause.SetActive(false); g.Busy = false; });

            AddMenuBtn(card, "Lanjutkan", ColGreen, -70f, () => { sPause.SetActive(false); g.Busy = false; });
            AddMenuBtn(card, "Simpan Game", ColAmber, -124f, () => { g.Save(); ShowFeed("Game tersimpan"); });
            AddMenuBtn(card, "Pengaturan", ColPanel, -178f, () => { RebuildSettingsRows(); sPause.SetActive(false); sSettings.SetActive(true); });
            AddMenuBtn(card, "Cara Main", ColPanel, -232f, () => { sPause.SetActive(false); sHelp.SetActive(true); });
            AddMenuBtn(card, "Kembali ke Menu", ColPanel, -286f, () =>
            {
                g.Save();
                g.Started = false; g.Busy = true;
                sPause.SetActive(false);
                ShowMainMenu();
            });
            AddMenuBtn(card, "Hapus Dunia Ini", ColRed, -340f, () =>
            {
                if (string.IsNullOrEmpty(g.WorldId)) return;
                AskConfirm("Hapus dunia \"" + g.WorldName + "\" selamanya?", () =>
                {
                    g.DeleteWorld(g.WorldId);
                    g.WorldId = null; g.Started = false; g.Busy = true;
                    sPause.SetActive(false);
                    ShowMainMenu();
                });
            });
        }

        private void BuildBagModal()
        {
            sBag = MakeModalBackdrop("BagModal", safeRoot, new Color(0f, 0f, 0f, 0.6f));
            RectTransform card = MakePanel(sBag.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(560f, 500f), ColWood, ColGold);

            Button bClose = MakeBtn(card, "X", ColRed, ColCream, 16, () => { sBag.SetActive(false); g.Busy = false; });
            SetRect(bClose.GetComponent<RectTransform>(), new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(-10f, -10f), new Vector2(38f, 36f));

            Button tabBag = MakeBtn(card, "TAS", ColGreen, ColBgDark, 15, () => { craftTab = false; RefreshBagContent(); });
            SetRect(tabBag.GetComponent<RectTransform>(), new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(14f, -10f), new Vector2(120f, 36f));
            bagTabImg = tabBag.GetComponent<Image>(); bagTabBtnTxt = tabBag.GetComponentInChildren<Text>();

            Button tabCraft = MakeBtn(card, "BUAT", ColPanel, ColCream, 15, () => { craftTab = true; RefreshBagContent(); });
            SetRect(tabCraft.GetComponent<RectTransform>(), new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(142f, -10f), new Vector2(120f, 36f));
            craftTabImg = tabCraft.GetComponent<Image>(); craftTabBtnTxt = tabCraft.GetComponentInChildren<Text>();

            bagContent = MakeScrollArea(card, 56f, 14f);
        }

        private void OpenBag(bool craft)
        {
            if (g.Busy) return;
            g.Busy = true;
            craftTab = craft;
            moveMode = false;
            sBag.SetActive(true);
            RefreshBagContent();
        }

        private void RefreshBagContent()
        {
            for (int i = bagContent.childCount - 1; i >= 0; i--) UnityEngine.Object.Destroy(bagContent.GetChild(i).gameObject);
            bagTabImg.color = !craftTab ? ColGreen : ColPanel;
            bagTabBtnTxt.color = !craftTab ? ColBgDark : ColCream;
            craftTabImg.color = craftTab ? ColGreen : ColPanel;
            craftTabBtnTxt.color = craftTab ? ColBgDark : ColCream;

            if (!craftTab)
            {
                AddBagLabel("HOTBAR");
                AddSlotGrid(0, 8);
                AddBagLabel("TAS");
                AddSlotGrid(8, 24);

                RectTransform box = MakeRowBox(bagContent, 92f, ColSlot);
                Slot s = (selSlot >= 0 && selSlot < Inventory.Size) ? g.Inv.slots[selSlot] : new Slot();
                if (!s.empty)
                {
                    ItemDef it = GameData.Items.ContainsKey(s.id) ? GameData.Items[s.id] : null;
                    string nm = it != null ? it.name : s.id;
                    Text title = MakeText(box, "<color=#ffd77a><b>" + nm + " x" + s.n + "</b></color>", 14, TextAnchor.UpperLeft, ColCream);
                    title.supportRichText = true;
                    SetRect(title.rectTransform, new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(0f, 1f), new Vector2(10f, -6f), new Vector2(-20f, 24f));

                    float bx = 10f;
                    if (it != null && it.kind == ItemKind.Food)
                    {
                        AddMiniBtn(box, s.id == "gelasA" ? "Minum" : "Makan", ColGreen, ref bx, 78f, () =>
                        {
                            string eid = s.id;
                            sBag.SetActive(false); g.Busy = false;
                            if (eid == "gelasA") g.Eat(eid);
                            else AskEat(it.name, () => g.Eat(eid), null);
                        });
                    }
                    if (it != null && (it.kind == ItemKind.Tool || it.kind == ItemKind.Put || it.kind == ItemKind.Food || it.kind == ItemKind.Cup || it.kind == ItemKind.Rod))
                    {
                        AddMiniBtn(box, selSlot == g.Inv.held ? "Lepas" : "Pegang", ColAmber, ref bx, 78f, () =>
                        {
                            g.Inv.held = (selSlot == g.Inv.held) ? -1 : selSlot;
                            g.Inv.dirty = true;
                            sBag.SetActive(false); g.Busy = false;
                        });
                    }
                    AddMiniBtn(box, selSlot >= 8 ? "Ke Hotbar" : "Ke Tas", ColPanel, ref bx, 90f, () =>
                    {
                        int lo = selSlot >= 8 ? 0 : 8, hi = selSlot >= 8 ? 8 : 24;
                        int k = -1;
                        for (int q = lo; q < hi; q++) if (g.Inv.slots[q].empty) { k = q; break; }
                        if (k < 0) for (int q = lo; q < hi; q++) if (!g.Inv.slots[q].empty && g.Inv.slots[q].id == s.id && g.Inv.slots[q].n < GameData.MaxStack(s.id)) { k = q; break; }
                        if (k < 0) { ShowFeed(selSlot >= 8 ? "Hotbar penuh, pakai Pindah" : "Tas penuh"); return; }
                        g.Inv.MoveSlot(selSlot, k); moveMode = false; selSlot = k; RefreshBagContent();
                    });
                    AddMiniBtn(box, moveMode ? "Ketuk tujuan.." : "Pindah", moveMode ? ColGreen : ColPanel, ref bx, 96f, () =>
                    {
                        moveMode = !moveMode; RefreshBagContent();
                    });
                    AddMiniBtn(box, "Buang 1", ColRed, ref bx, 78f, () =>
                    {
                        string did = s.id;
                        g.Inv.Remove(did, 1);
                        Vector2 fw = g.Forward;
                        g.World.SpawnDrop(did, 1, g.PlayerPos + new Vector3(fw.x * 0.8f, 1.2f, fw.y * 0.8f),
                            new Vector3(fw.x * 3f, 2.5f, fw.y * 3f), 2f);
                        RefreshBagContent();
                    });
                }
                else
                {
                    Text hint = MakeText(box, moveMode ? "Ketuk slot tujuan untuk menukar." : "Pilih barang lalu Pegang / Pindah / Buang.", 13, TextAnchor.MiddleLeft, ColCream);
                    SetRect(hint.rectTransform, new Vector2(0f, 0f), new Vector2(1f, 1f), new Vector2(0f, 0.5f), new Vector2(10f, 0f), new Vector2(-20f, 0f));
                }

                float bw = g.Inv.BagWeight();
                Text wTxt = MakeText(bagContent, "Beban: " + Mathf.RoundToInt(bw) + "/" + Mathf.RoundToInt(GameData.BagCapacity) + (bw > GameData.BagCapacity * 0.5f ? " (berat memperlambat lari)" : ""),
                    12, TextAnchor.MiddleLeft, ColGold);
                wTxt.rectTransform.sizeDelta = new Vector2(500f, 22f);
            }
            else
            {
                foreach (Recipe r in GameData.Recipes)
                {
                    Recipe rec = r;
                    bool can = g.Inv.CanCraft(rec);
                    ItemDef resDef = GameData.Items[rec.id];
                    RectTransform row = MakeRowBox(bagContent, 62f, ColSlot);

                    Image ic = new GameObject("Icon").AddComponent<Image>();
                    ic.transform.SetParent(row, false);
                    ic.sprite = RimbaIcons.GetSprite(rec.id);
                    ic.preserveAspect = true;
                    SetRect(ic.rectTransform, new Vector2(0f, 0.5f), new Vector2(0f, 0.5f), new Vector2(0f, 0.5f), new Vector2(10f, 0f), new Vector2(40f, 40f));

                    string need = "";
                    foreach (var kv in rec.cost)
                    {
                        int have = g.Inv.Count(kv.Key);
                        string kn = GameData.Items.ContainsKey(kv.Key) ? GameData.Items[kv.Key].name : kv.Key;
                        string col = have >= kv.Value ? "#9ef07a" : "#ff8278";
                        if (need.Length > 0) need += ", ";
                        need += "<color=" + col + ">" + kn + " " + have + "/" + kv.Value + "</color>";
                    }
                    Text info = MakeText(row, "<color=#ffd77a><b>" + resDef.name + (rec.count > 1 ? " x" + rec.count : "") + "</b></color>\n" + need,
                        12, TextAnchor.MiddleLeft, ColCream);
                    info.supportRichText = true;
                    SetRect(info.rectTransform, new Vector2(0f, 0f), new Vector2(1f, 1f), new Vector2(0f, 0.5f), new Vector2(58f, 0f), new Vector2(-190f, 0f));

                    Button b1 = MakeBtn(row, "Buat", can ? ColGreen : ColWood, ColBgDark, 13, () => { if (g.Inv.Craft(rec, false)) { g.Sfx("craft"); RefreshBagContent(); } });
                    b1.interactable = can;
                    SetRect(b1.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-72f, 0f), new Vector2(60f, 36f));

                    Button bMax = MakeBtn(row, "Max", can ? ColAmber : ColWood, ColBgDark, 13, () => { if (g.Inv.Craft(rec, true)) { g.Sfx("craft"); RefreshBagContent(); } });
                    bMax.interactable = can;
                    SetRect(bMax.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-8f, 0f), new Vector2(58f, 36f));
                }
            }
        }

        private void AddBagLabel(string txt)
        {
            Text t = MakeText(bagContent, txt, 12, TextAnchor.MiddleLeft, ColGold);
            t.rectTransform.sizeDelta = new Vector2(500f, 20f);
        }

        private void AddSlotGrid(int from, int to)
        {
            int count = to - from;
            int rows = Mathf.CeilToInt(count / 8f);
            RectTransform holder = MakeRowBox(bagContent, rows * 58f + 4f, new Color(0, 0, 0, 0));
            for (int i = from; i < to; i++)
            {
                int idx = i;
                int c = (i - from) % 8, r = (i - from) / 8;
                Slot s = g.Inv.slots[idx];
                Color bgC = (moveMode && idx == selSlot) ? ColAmber : (idx == selSlot ? ColGold : (idx == g.Inv.held ? ColGreen : ColSlot));
                RectTransform cell = MakePanel(holder, new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(0f, 1f),
                    new Vector2(6f + c * 62f, -4f - r * 58f), new Vector2(54f, 54f), bgC, ColWood);
                if (!s.empty)
                {
                    Image ic = new GameObject("Ic").AddComponent<Image>();
                    ic.transform.SetParent(cell, false);
                    ic.sprite = RimbaIcons.GetSprite(s.id); ic.preserveAspect = true;
                    StretchFull(ic.rectTransform, 6f);
                    Text cnt = MakeText(cell, s.n.ToString(), 12, TextAnchor.LowerRight, ColCream);
                    StretchFull(cnt.rectTransform, 3f);
                    cnt.gameObject.AddComponent<Outline>().effectColor = Color.black;
                }
                Button b = cell.gameObject.AddComponent<Button>();
                b.targetGraphic = cell.GetComponent<Image>();
                b.onClick.AddListener(() =>
                {
                    g.Sfx("ui");
                    if (moveMode && selSlot >= 0 && !g.Inv.slots[selSlot].empty && idx != selSlot)
                    {
                        g.Inv.MoveSlot(selSlot, idx);
                        moveMode = false; selSlot = idx;
                    }
                    else { moveMode = false; selSlot = idx; }
                    RefreshBagContent();
                });
            }
        }

        private void AddMiniBtn(Transform p, string label, Color col, ref float x, float w, Action click)
        {
            Button b = MakeBtn(p, label, col, ColCream, 12, click);
            SetRect(b.GetComponent<RectTransform>(), new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(x, 12f), new Vector2(w, 34f));
            x += w + 6f;
        }

        private void BuildDeath()
        {
            sDeath = MakeModalBackdrop("DeathModal", safeRoot, new Color(0.2f, 0f, 0f, 0.72f));
            RectTransform card = MakePanel(sDeath.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(360f, 210f), ColWood, ColRed);
            Text ttl = MakeText(card, "BOY KEHABISAN NYAWA!", 22, TextAnchor.MiddleCenter, ColRed);
            SetRect(ttl.rectTransform, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0f, -24f), new Vector2(320f, 36f));
            Text sub = MakeText(card, "Kamu pingsan di alam liar.", 14, TextAnchor.MiddleCenter, ColCream);
            SetRect(sub.rectTransform, new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0.5f, 1f), new Vector2(0f, -70f), new Vector2(320f, 28f));
            Button rb = MakeBtn(card, "Bangun Kembali", ColGreen, ColBgDark, 16, () => { sDeath.SetActive(false); g.Respawn(); });
            SetRect(rb.GetComponent<RectTransform>(), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0f, 24f), new Vector2(220f, 46f));
        }

        private void BuildConfirmModal()
        {
            sConfirm = MakeModalBackdrop("ConfirmModal", safeRoot, new Color(0f, 0f, 0f, 0.65f));
            RectTransform card = MakePanel(sConfirm.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                Vector2.zero, new Vector2(380f, 185f), ColWood, ColGold);
            cfmText = MakeText(card, "", 16, TextAnchor.MiddleCenter, ColCream);
            SetRect(cfmText.rectTransform, new Vector2(0f, 0.38f), new Vector2(1f, 0.92f), new Vector2(0.5f, 0.5f), Vector2.zero, new Vector2(-28f, 0f));

            Button bNo = MakeBtn(card, "Tidak", ColPanel, ColCream, 15, () => { sConfirm.SetActive(false); cfmNoAction?.Invoke(); });
            SetRect(bNo.GetComponent<RectTransform>(), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(-74f, 18f), new Vector2(124f, 42f));

            Button bYes = MakeBtn(card, "Ya", ColGreen, ColBgDark, 15, () => { sConfirm.SetActive(false); cfmYesAction?.Invoke(); });
            SetRect(bYes.GetComponent<RectTransform>(), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(0.5f, 0f), new Vector2(74f, 18f), new Vector2(124f, 42f));
        }

        // ---- Runtime Updates ---------------------------------------------
        public void ApplyLayoutSettings()
        {
            SettingsData S = g.Settings;
            if (clkRect != null) clkRect.gameObject.SetActive(S.clk);
            if (txtFps != null) txtFps.gameObject.SetActive(S.fps);
            if (joyContainer != null) joyContainer.sizeDelta = Vector2.one * (132f * RM.Clamp(S.joy, 0.7f, 1.5f));

            bool lefty = S.left;
            if (leftCluster != null && rightCluster != null)
            {
                if (lefty)
                {
                    leftCluster.anchorMin = leftCluster.anchorMax = leftCluster.pivot = new Vector2(1f, 0f);
                    leftCluster.anchoredPosition = new Vector2(-18f, 18f);
                    rightCluster.anchorMin = rightCluster.anchorMax = rightCluster.pivot = new Vector2(0f, 0f);
                    rightCluster.anchoredPosition = new Vector2(18f, 18f);
                    SetRect(actBtnRect, new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(16f, 20f), new Vector2(96f, 96f));
                    SetRect(jmpBtnRect, new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(0f, 0f), new Vector2(126f, 20f), new Vector2(72f, 72f));
                }
                else
                {
                    leftCluster.anchorMin = leftCluster.anchorMax = leftCluster.pivot = new Vector2(0f, 0f);
                    leftCluster.anchoredPosition = new Vector2(18f, 18f);
                    rightCluster.anchorMin = rightCluster.anchorMax = rightCluster.pivot = new Vector2(1f, 0f);
                    rightCluster.anchoredPosition = new Vector2(-18f, 18f);
                    SetRect(actBtnRect, new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-16f, 20f), new Vector2(96f, 96f));
                    SetRect(jmpBtnRect, new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(-126f, 20f), new Vector2(72f, 72f));
                }
            }
        }

        private void ApplySafeArea(bool force = false)
        {
            Rect sa = Screen.safeArea;
            if (!force && sa == lastSafeArea && Screen.width == lastW && Screen.height == lastH) return;
            lastSafeArea = sa; lastW = Screen.width; lastH = Screen.height;
            if (Screen.width <= 0 || Screen.height <= 0 || safeRoot == null) return;
            safeRoot.anchorMin = new Vector2(sa.x / Screen.width, sa.y / Screen.height);
            safeRoot.anchorMax = new Vector2((sa.x + sa.width) / Screen.width, (sa.y + sa.height) / Screen.height);
            safeRoot.offsetMin = Vector2.zero; safeRoot.offsetMax = Vector2.zero;
        }

        public void Tick(float dt)
        {
            ApplySafeArea();

            if (feedTimer > 0f)
            {
                feedTimer -= dt;
                if (feedTimer <= 0f && txtFeed != null) txtFeed.gameObject.SetActive(false);
            }
            if (dmgAlpha > 0f && imgDmg != null)
            {
                dmgAlpha = Mathf.Max(0f, dmgAlpha - dt * 2.5f);
                imgDmg.color = new Color(0.85f, 0.1f, 0.1f, dmgAlpha);
            }
            if (imgSleep != null) imgSleep.color = new Color(0f, 0f, 0f, RM.Clamp01(g.SleepFade));

            if (g.Settings.fps && txtFps != null)
            {
                fpsAccum += Time.unscaledDeltaTime;
                fpsFrames++;
                if (fpsAccum >= 0.4f)
                {
                    txtFps.text = Mathf.RoundToInt(fpsFrames / fpsAccum) + " FPS";
                    fpsAccum = 0f; fpsFrames = 0;
                }
            }

            // Fishing & Grill HUD live update
            if (g.Fishing != null)
            {
                Fishing fi = g.Fishing;
                bool showInfo = fi.state != Fishing.State.Idle && !string.IsNullOrEmpty(fi.infoText);
                txtFishInfo.transform.parent.gameObject.SetActive(showInfo);
                if (showInfo) txtFishInfo.text = fi.infoText;

                bool fight = fi.fightActive;
                fishPanelGo.SetActive(fight);
                btnFishL.SetActive(fight); btnFishR.SetActive(fight); btnFishG.SetActive(fight);
                if (fight)
                {
                    txtFishName.text = fi.fishName;
                    txtFishDir.text = fi.directionText;
                    txtFishDist.text = fi.distance.ToString("0.0") + "m";
                    float tn = RM.Clamp01(fi.tension);
                    barTension.anchorMax = new Vector2(tn, 1f);
                    barTensionImg.color = tn > 0.78f ? ColRed : tn > 0.5f ? ColAmber : RM.Hex(0x4aa3f0);
                    barFishStam.anchorMax = new Vector2(RM.Clamp01(fi.fishStamina), 1f);
                }

                bool gr = fi.grillActive;
                grillPanelGo.SetActive(gr);
                btnGrillFlip.SetActive(gr); btnGrillLift.SetActive(gr);
                if (gr)
                {
                    txtGrillName.text = "Bakar " + fi.grillName;
                    float a = RM.Clamp01(fi.grillA / 1.15f), b = RM.Clamp01(fi.grillB / 1.15f);
                    grillMarkA.anchorMin = new Vector2(a, 0f); grillMarkA.anchorMax = new Vector2(a, 1f);
                    grillMarkB.anchorMin = new Vector2(b, 0f); grillMarkB.anchorMax = new Vector2(b, 1f);
                    imgGrillFlipBg.color = fi.grillFlipHint ? Color.Lerp(ColAmber, Color.white, 0.35f + 0.35f * Mathf.Sin(Time.time * 8f)) : ColAmber;
                    imgGrillLiftBg.color = fi.grillLiftHint ? Color.Lerp(ColGreen, Color.white, 0.35f + 0.35f * Mathf.Sin(Time.time * 8f)) : ColPanel;
                    txtGrillStat.text = fi.grillFlipHint ? "Sisi bawah matang, BALIK sekarang!" :
                        fi.grillLiftHint ? "Matang sempurna! Tekan ANGKAT!" : "Panggang merata kedua sisi";
                }
            }

            // Boat HUD toggle & live readout
            bool onBoat = g.Boat != null;
            if (boatGroup.activeSelf != onBoat) boatGroup.SetActive(onBoat);
            if (onFootGroup.activeSelf == onBoat) onFootGroup.SetActive(!onBoat);
            if (onBoat)
            {
                whlKnob.localRotation = Quaternion.Euler(0f, 0f, -g.Boats.wheelAngle * Mathf.Rad2Deg);
                float thrNorm = RM.Clamp01((g.Boats.throttle + 0.4f) / 1.4f);
                thrKnob.anchorMin = thrKnob.anchorMax = new Vector2(0.5f, thrNorm);
                thrKnob.anchoredPosition = Vector2.zero;
                txtBoatInfo.text = g.Boats.ThrottleText() + " · " + g.Boats.Knots() + " kt";
                imgAncBg.color = g.Boats.anchored ? ColGreen : ColPanel;
            }
        }

        public void Refresh()
        {
            if (g.Player == null) return;
            PlayerState s = g.Player.s;
            barHp.anchorMax = new Vector2(RM.Clamp01(s.hp / 100f), 1f);
            barHu.anchorMax = new Vector2(RM.Clamp01(s.hu / 100f), 1f);
            barTh.anchorMax = new Vector2(RM.Clamp01(s.th / 100f), 1f);
            barSt.anchorMax = new Vector2(RM.Clamp01(s.st / 100f), 1f);
            barStImg.color = s.exh ? RM.Hex(0xd06a4a) : RM.Hex(0x7ad06a);

            if (imgTempVignette != null)
            {
                float c = s.cold, h = s.hot;
                imgTempVignette.color = c >= h ? new Color(0.35f, 0.62f, 1f, c * 0.35f) : new Color(1f, 0.45f, 0.15f, h * 0.35f);
            }

            float hr = (g.T * 24f + 6f) % 24f;
            int hh = Mathf.FloorToInt(hr), mm = Mathf.Min(59, Mathf.FloorToInt((hr - hh) * 60f));
            txtClk.text = "Hari " + g.Day + "  " + hh.ToString("00") + ":" + mm.ToString("00") + "  " +
                          g.Weather.WeatherWord + "  <color=" + g.Weather.TempColor + ">" + s.tp.ToString("0.0") + "°C</color>";

            string held = g.Inv.HeldId();
            imgActIcon.sprite = RimbaIcons.GetSprite(!string.IsNullOrEmpty(held) ? held : "hand");
            imgSitIcon.sprite = RimbaIcons.GetSprite(s.sit ? "stand" : "sit");
            imgSitBg.color = s.sit ? ColGreen : ColWood;
            imgRunBg.color = s.run ? ColGreen : ColWood;

            if (g.Inv.dirty)
            {
                g.Inv.dirty = false;
                for (int i = 0; i < Inventory.Hotbar; i++)
                {
                    Slot sl = g.Inv.slots[i];
                    hbBg[i].color = (i == g.Inv.held) ? ColGreen : ColSlot;
                    if (!sl.empty)
                    {
                        hbIcon[i].sprite = RimbaIcons.GetSprite(sl.id);
                        hbIcon[i].enabled = true;
                        hbCount[i].text = sl.n > 1 ? sl.n.ToString() : "";
                    }
                    else
                    {
                        hbIcon[i].enabled = false;
                        hbCount[i].text = "";
                    }
                }
                if (sBag.activeSelf) RefreshBagContent();
            }
        }

        // ---- UI Factories ------------------------------------------------
        private Image MakeOverlay(string name, Transform parent, Color col, bool raycast)
        {
            GameObject go = new GameObject(name);
            go.transform.SetParent(parent, false);
            RectTransform r = go.AddComponent<RectTransform>();
            StretchFull(r);
            Image img = go.AddComponent<Image>();
            img.color = col; img.raycastTarget = raycast;
            return img;
        }

        private GameObject MakeModalBackdrop(string name, Transform parent, Color col)
        {
            GameObject go = new GameObject(name);
            go.transform.SetParent(parent, false);
            RectTransform r = go.AddComponent<RectTransform>();
            StretchFull(r);
            Image img = go.AddComponent<Image>();
            img.color = col; img.raycastTarget = true;
            return go;
        }

        private RectTransform MakeContainer(Transform parent, string name)
        {
            GameObject go = new GameObject(name);
            go.transform.SetParent(parent, false);
            return go.AddComponent<RectTransform>();
        }

        private RectTransform MakePanel(Transform parent, Vector2 amin, Vector2 amax, Vector2 pivot, Vector2 pos, Vector2 size, Color bg, Color border, bool circle = false)
        {
            GameObject go = new GameObject("Panel");
            go.transform.SetParent(parent, false);
            RectTransform r = go.AddComponent<RectTransform>();
            SetRect(r, amin, amax, pivot, pos, size);
            Image img = go.AddComponent<Image>();
            img.sprite = circle ? circleSprite : roundedSprite;
            img.type = circle ? Image.Type.Simple : Image.Type.Sliced;
            img.color = bg;
            Outline o = go.AddComponent<Outline>();
            o.effectColor = border;
            o.effectDistance = new Vector2(2f, -2f);
            return r;
        }

        private RectTransform MakeStatBar(RectTransform parent, string iconId, float y, Color fillCol)
        {
            Image ic = new GameObject("Ic_" + iconId).AddComponent<Image>();
            ic.transform.SetParent(parent, false);
            ic.sprite = RimbaIcons.GetSprite(iconId);
            ic.preserveAspect = true;
            SetRect(ic.rectTransform, new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(0f, 0.5f), new Vector2(8f, y), new Vector2(18f, 18f));

            RectTransform track = MakePanel(parent, new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(0f, 0.5f),
                new Vector2(32f, y), new Vector2(-42f, 12f), ColBgDark, ColSlot);
            GameObject fGo = new GameObject("Fill");
            fGo.transform.SetParent(track, false);
            RectTransform fr = fGo.AddComponent<RectTransform>();
            fr.anchorMin = Vector2.zero; fr.anchorMax = Vector2.one; fr.offsetMin = Vector2.zero; fr.offsetMax = Vector2.zero;
            Image fImg = fGo.AddComponent<Image>();
            fImg.sprite = roundedSprite; fImg.type = Image.Type.Sliced; fImg.color = fillCol;
            return fr;
        }

        private RectTransform MakeSimpleBar(Transform parent, float y, float h, Color col, bool hasBreakMark)
        {
            RectTransform track = MakePanel(parent, new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(0.5f, 0.5f),
                new Vector2(0f, y), new Vector2(-20f, h), RM.Hex(0x1f2b36), ColSlot);
            GameObject fGo = new GameObject("Fill");
            fGo.transform.SetParent(track, false);
            RectTransform fr = fGo.AddComponent<RectTransform>();
            fr.anchorMin = Vector2.zero; fr.anchorMax = new Vector2(0f, 1f); fr.offsetMin = Vector2.zero; fr.offsetMax = Vector2.zero;
            Image fImg = fGo.AddComponent<Image>(); fImg.color = col;
            if (hasBreakMark)
            {
                GameObject mk = new GameObject("BreakMark");
                mk.transform.SetParent(track, false);
                RectTransform mr = mk.AddComponent<RectTransform>();
                mr.anchorMin = new Vector2(0.84f, 0f); mr.anchorMax = new Vector2(0.84f, 1f);
                mr.sizeDelta = new Vector2(3f, 0f);
                mk.AddComponent<Image>().color = new Color(1f, 1f, 1f, 0.7f);
            }
            return fr;
        }

        private RectTransform MakeGrillBar(Transform parent, string label, float y)
        {
            Text lb = MakeText(parent, label, 11, TextAnchor.MiddleLeft, ColCream);
            SetRect(lb.rectTransform, new Vector2(0f, 1f), new Vector2(0.38f, 1f), new Vector2(0f, 0.5f), new Vector2(10f, y), new Vector2(-10f, 20f));
            RectTransform track = MakePanel(parent, new Vector2(0.38f, 1f), new Vector2(1f, 1f), new Vector2(0.5f, 0.5f),
                new Vector2(-4f, y), new Vector2(-14f, 16f), Color.white, ColGold);
            track.GetComponent<Image>().sprite = gradGrillSprite;
            track.GetComponent<Image>().type = Image.Type.Simple;

            GameObject mGo = new GameObject("Marker");
            mGo.transform.SetParent(track, false);
            RectTransform mr = mGo.AddComponent<RectTransform>();
            mr.anchorMin = Vector2.zero; mr.anchorMax = new Vector2(0f, 1f); mr.sizeDelta = new Vector2(4f, 6f);
            mGo.AddComponent<Image>().color = Color.white;
            return mr;
        }

        private Text MakeText(Transform parent, string content, int size, TextAnchor align, Color col)
        {
            GameObject go = new GameObject("Text");
            go.transform.SetParent(parent, false);
            RectTransform r = go.AddComponent<RectTransform>();
            StretchFull(r);
            Text t = go.AddComponent<Text>();
            t.font = uiFont; t.text = content; t.fontSize = size; t.alignment = align; t.color = col;
            t.horizontalOverflow = HorizontalWrapMode.Wrap; t.verticalOverflow = VerticalWrapMode.Overflow;
            return t;
        }

        private Button MakeBtn(Transform parent, string label, Color bg, Color fg, int size, Action click)
        {
            GameObject go = new GameObject("Btn_" + label);
            go.transform.SetParent(parent, false);
            go.AddComponent<RectTransform>();
            Image img = go.AddComponent<Image>();
            img.sprite = roundedSprite; img.type = Image.Type.Sliced; img.color = bg;
            Outline o = go.AddComponent<Outline>();
            o.effectColor = ColBgDark; o.effectDistance = new Vector2(1.5f, -1.5f);
            Button b = go.AddComponent<Button>();
            b.targetGraphic = img;
            b.onClick.AddListener(() => { g.Sfx("ui"); click?.Invoke(); });
            Text t = MakeText(go.transform, label, size, TextAnchor.MiddleCenter, fg);
            t.fontStyle = FontStyle.Bold;
            return b;
        }

        private void MakeIconBtn(Transform parent, string iconId, Color bg, Vector2 pos, Vector2 size, Action click)
        {
            Button b = MakeBtn(parent, "", bg, ColCream, 12, click);
            SetRect(b.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), pos, size);
            Image ic = new GameObject("Ic").AddComponent<Image>();
            ic.transform.SetParent(b.transform, false);
            ic.sprite = RimbaIcons.GetSprite(iconId); ic.preserveAspect = true;
            StretchFull(ic.rectTransform, 8f);
        }

        private GameObject MakeCircleButton(Transform parent, string name, Color bg, Vector2 pos, Vector2 size, out Image ic, string iconId)
        {
            GameObject go = new GameObject(name);
            go.transform.SetParent(parent, false);
            SetRect(go.AddComponent<RectTransform>(), new Vector2(1f, 0f), new Vector2(1f, 0f), new Vector2(1f, 0f), pos, size);
            Image img = go.AddComponent<Image>(); img.sprite = circleSprite; img.color = bg;
            go.AddComponent<Outline>().effectColor = ColBgDark;
            GameObject iGo = new GameObject("Ic");
            iGo.transform.SetParent(go.transform, false);
            ic = iGo.AddComponent<Image>(); ic.sprite = RimbaIcons.GetSprite(iconId); ic.preserveAspect = true;
            StretchFull(ic.rectTransform, size.x * 0.22f);
            return go;
        }

        private GameObject MakeCircleHoldBtn(Transform parent, string txt, Color bg, Vector2 pos, Vector2 size, bool leftSide, Action<bool> onHold)
        {
            GameObject go = new GameObject("Hold_" + txt);
            go.transform.SetParent(parent, false);
            float ax = leftSide ? 0f : 1f;
            SetRect(go.AddComponent<RectTransform>(), new Vector2(ax, 0f), new Vector2(ax, 0f), new Vector2(ax, 0f), pos, size);
            Image img = go.AddComponent<Image>(); img.sprite = circleSprite; img.color = bg;
            go.AddComponent<Outline>().effectColor = ColBgDark;
            Text lb = MakeText(go.transform, txt, 16, TextAnchor.MiddleCenter, ColCream); lb.fontStyle = FontStyle.Bold;
            go.AddComponent<HoldBoolHandler>().onHold = onHold;
            return go;
        }

        private void MakeHeader(Transform card, string title, Action close)
        {
            RectTransform bar = MakePanel(card, new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(0.5f, 1f),
                new Vector2(0f, -8f), new Vector2(-16f, 40f), ColRed, ColGold);
            Text t = MakeText(bar, title, 18, TextAnchor.MiddleCenter, ColCream); t.fontStyle = FontStyle.Bold;
            Button xb = MakeBtn(bar, "X", ColBgDark, ColCream, 15, close);
            SetRect(xb.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-6f, 0f), new Vector2(32f, 30f));
        }

        private InputField MakeLabeledInput(Transform p, string label, string defVal, float y)
        {
            MakeRowLabel(p, label, y);
            RectTransform box = MakePanel(p, new Vector2(1f, 1f), new Vector2(1f, 1f), new Vector2(1f, 1f),
                new Vector2(-24f, y + 4f), new Vector2(220f, 34f), ColSlot, ColAmber);
            Text txt = MakeText(box, "", 14, TextAnchor.MiddleLeft, ColCream);
            txt.supportRichText = false;
            StretchFull(txt.rectTransform, 6f);
            InputField inf = box.gameObject.AddComponent<InputField>();
            inf.lineType = InputField.LineType.SingleLine;
            inf.textComponent = txt; inf.text = defVal;
            return inf;
        }

        private void MakeRowLabel(Transform p, string label, float y)
        {
            Text l = MakeText(p, label, 14, TextAnchor.MiddleLeft, ColCream);
            SetRect(l.rectTransform, new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(0f, 1f), new Vector2(24f, y), new Vector2(170f, 30f));
        }

        private Transform MakeScrollArea(Transform parent, float top, float bottom)
        {
            GameObject svGo = new GameObject("Scroll");
            svGo.transform.SetParent(parent, false);
            RectTransform svr = svGo.AddComponent<RectTransform>();
            svr.anchorMin = Vector2.zero; svr.anchorMax = Vector2.one;
            svr.offsetMin = new Vector2(14f, bottom); svr.offsetMax = new Vector2(-14f, -top);
            svGo.AddComponent<Image>().color = new Color(0f, 0f, 0f, 0.15f);
            svGo.AddComponent<Mask>().showMaskGraphic = true;
            ScrollRect sr = svGo.AddComponent<ScrollRect>();
            sr.horizontal = false; sr.vertical = true; sr.scrollSensitivity = 25f;

            GameObject ct = new GameObject("Content");
            ct.transform.SetParent(svGo.transform, false);
            RectTransform cr = ct.AddComponent<RectTransform>();
            cr.anchorMin = new Vector2(0f, 1f); cr.anchorMax = new Vector2(1f, 1f); cr.pivot = new Vector2(0.5f, 1f);
            cr.sizeDelta = new Vector2(0f, 0f);
            VerticalLayoutGroup vlg = ct.AddComponent<VerticalLayoutGroup>();
            vlg.spacing = 6f; vlg.padding = new RectOffset(6, 6, 6, 6);
            vlg.childControlWidth = true; vlg.childControlHeight = false; vlg.childForceExpandHeight = false;
            ct.AddComponent<ContentSizeFitter>().verticalFit = ContentSizeFitter.FitMode.PreferredSize;
            sr.content = cr;
            return ct.transform;
        }

        private RectTransform MakeRowBox(Transform parent, float h, Color bg)
        {
            GameObject go = new GameObject("Row");
            go.transform.SetParent(parent, false);
            RectTransform r = go.AddComponent<RectTransform>(); r.sizeDelta = new Vector2(0f, h);
            LayoutElement le = go.AddComponent<LayoutElement>(); le.minHeight = h; le.preferredHeight = h;
            if (bg.a > 0.01f) { Image im = go.AddComponent<Image>(); im.sprite = roundedSprite; im.type = Image.Type.Sliced; im.color = bg; }
            return r;
        }

        private void AddSettingSection(string title)
        {
            Text t = MakeText(settingsContent, title, 14, TextAnchor.MiddleCenter, ColGold);
            t.fontStyle = FontStyle.Bold;
            LayoutElement le = t.gameObject.AddComponent<LayoutElement>(); le.minHeight = 28f; le.preferredHeight = 28f;
        }

        private void AddSettingNote(string note)
        {
            Text t = MakeText(settingsContent, note, 11, TextAnchor.MiddleLeft, new Color(ColCream.r, ColCream.g, ColCream.b, 0.78f));
            LayoutElement le = t.gameObject.AddComponent<LayoutElement>(); le.minHeight = 36f; le.preferredHeight = 36f;
        }

        private void AddSettingToggle(string label, bool val, Action<bool> onChange)
        {
            RectTransform row = MakeRowBox(settingsContent, 38f, ColSlot);
            Text lb = MakeText(row, label, 14, TextAnchor.MiddleLeft, ColCream);
            SetRect(lb.rectTransform, new Vector2(0f, 0f), new Vector2(0.7f, 1f), new Vector2(0f, 0.5f), new Vector2(12f, 0f), new Vector2(-12f, 0f));
            Button b = MakeBtn(row, val ? "Aktif" : "Mati", val ? ColGreen : ColPanel, val ? ColBgDark : ColCream, 13, null);
            SetRect(b.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-8f, 0f), new Vector2(88f, 30f));
            bool cur = val;
            b.onClick.AddListener(() =>
            {
                cur = !cur;
                b.GetComponent<Image>().color = cur ? ColGreen : ColPanel;
                b.GetComponentInChildren<Text>().text = cur ? "Aktif" : "Mati";
                b.GetComponentInChildren<Text>().color = cur ? ColBgDark : ColCream;
                onChange(cur);
            });
        }

        private void AddSettingSlider(string label, float val, float min, float max, Action<float> onChange)
        {
            RectTransform row = MakeRowBox(settingsContent, 38f, ColSlot);
            Text lb = MakeText(row, label, 14, TextAnchor.MiddleLeft, ColCream);
            SetRect(lb.rectTransform, new Vector2(0f, 0f), new Vector2(0.5f, 1f), new Vector2(0f, 0.5f), new Vector2(12f, 0f), new Vector2(-12f, 0f));

            GameObject slGo = new GameObject("Slider");
            slGo.transform.SetParent(row, false);
            RectTransform sr = slGo.AddComponent<RectTransform>();
            SetRect(sr, new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-10f, 0f), new Vector2(170f, 22f));

            GameObject bg = new GameObject("Bg"); bg.transform.SetParent(slGo.transform, false);
            RectTransform bgr = bg.AddComponent<RectTransform>(); StretchFull(bgr); bgr.sizeDelta = new Vector2(0f, -10f);
            bg.AddComponent<Image>().color = ColBgDark;

            GameObject handle = new GameObject("Handle"); handle.transform.SetParent(slGo.transform, false);
            RectTransform hr = handle.AddComponent<RectTransform>(); hr.sizeDelta = new Vector2(20f, 20f);
            Image himg = handle.AddComponent<Image>(); himg.sprite = circleSprite; himg.color = ColGold;

            Slider sl = slGo.AddComponent<Slider>();
            sl.minValue = min; sl.maxValue = max; sl.value = val; sl.handleRect = hr; sl.targetGraphic = himg;
            sl.onValueChanged.AddListener(v => onChange(v));
        }

        private void AddSettingChoice(string label, string[] opts, int idx, Action<int> onChange)
        {
            RectTransform row = MakeRowBox(settingsContent, 38f, ColSlot);
            Text lb = MakeText(row, label, 14, TextAnchor.MiddleLeft, ColCream);
            SetRect(lb.rectTransform, new Vector2(0f, 0f), new Vector2(0.55f, 1f), new Vector2(0f, 0.5f), new Vector2(12f, 0f), new Vector2(-12f, 0f));
            int cur = Mathf.Clamp(idx, 0, opts.Length - 1);
            Button b = MakeBtn(row, opts[cur], ColAmber, ColBgDark, 13, null);
            SetRect(b.GetComponent<RectTransform>(), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(1f, 0.5f), new Vector2(-8f, 0f), new Vector2(140f, 30f));
            b.onClick.AddListener(() => { cur = (cur + 1) % opts.Length; b.GetComponentInChildren<Text>().text = opts[cur]; onChange(cur); });
        }

        private static void SetRect(RectTransform r, Vector2 amin, Vector2 amax, Vector2 pivot, Vector2 pos, Vector2 size)
        {
            r.anchorMin = amin; r.anchorMax = amax; r.pivot = pivot; r.anchoredPosition = pos; r.sizeDelta = size;
        }

        private static void StretchFull(RectTransform r, float pad = 0f)
        {
            r.anchorMin = Vector2.zero; r.anchorMax = Vector2.one;
            r.offsetMin = new Vector2(pad, pad); r.offsetMax = new Vector2(-pad, -pad);
        }
    }

    // ---- Multi-touch Pointer Handlers ------------------------------------
    internal sealed class CamPadHandler : MonoBehaviour, IPointerDownHandler, IDragHandler, IPointerUpHandler
    {
        private RimbaGame g;
        private readonly Dictionary<int, Vector2> ptrs = new Dictionary<int, Vector2>();
        private int lookId = int.MinValue;
        private Vector2 lastLook;
        private float prevPinch;

        public void Init(RimbaGame game) { g = game; }

        public void OnPointerDown(PointerEventData e)
        {
            ptrs[e.pointerId] = e.position;
            if (ptrs.Count == 1)
            {
                lookId = e.pointerId;
                lastLook = e.position;
                prevPinch = 0f;
                g.CamDragging = true;
            }
            else if (ptrs.Count == 2)
            {
                lookId = int.MinValue;
                prevPinch = PinchDist();
                g.CamDragging = true;
            }
        }

        public void OnDrag(PointerEventData e)
        {
            if (!ptrs.ContainsKey(e.pointerId)) return;
            ptrs[e.pointerId] = e.position;

            if (ptrs.Count >= 2)
            {
                float d = PinchDist();
                if (prevPinch > 1f && d > 1f) g.ZoomMul = RM.Clamp(g.ZoomMul * (prevPinch / d), 0.03f, 2.5f);
                prevPinch = d;
                return;
            }
            if (e.pointerId == lookId)
            {
                Vector2 d = e.position - lastLook;
                lastLook = e.position;
                g.Yaw += d.x * 0.006f * g.Settings.sens;
                g.Pitch = RM.Clamp(g.Pitch - d.y * 0.004f * g.Settings.sens, -0.95f, 1.2f);
            }
        }

        public void OnPointerUp(PointerEventData e)
        {
            ptrs.Remove(e.pointerId);
            prevPinch = 0f;
            if (e.pointerId == lookId) lookId = int.MinValue;
            if (ptrs.Count == 1)
            {
                foreach (var kv in ptrs) { lookId = kv.Key; lastLook = kv.Value; break; }
            }
            if (ptrs.Count == 0) g.CamDragging = false;
        }

        private void OnDisable()
        {
            ptrs.Clear();
            lookId = int.MinValue;
            prevPinch = 0f;
            if (g != null) g.CamDragging = false;
        }

        private float PinchDist()
        {
            Vector2 a = Vector2.zero, b = Vector2.zero;
            int idx = 0;
            foreach (var kv in ptrs) { if (idx == 0) a = kv.Value; else if (idx == 1) { b = kv.Value; break; } idx++; }
            return Vector2.Distance(a, b);
        }
    }

    internal sealed class JoystickHandler : MonoBehaviour, IPointerDownHandler, IDragHandler, IPointerUpHandler
    {
        private RimbaGame g;
        private RectTransform box, knob;
        private int pid = int.MinValue;

        public void Init(RimbaGame game, RectTransform b, RectTransform k) { g = game; box = b; knob = k; }

        public void OnPointerDown(PointerEventData e) { pid = e.pointerId; Move(e); }
        public void OnDrag(PointerEventData e) { if (e.pointerId == pid) Move(e); }
        public void OnPointerUp(PointerEventData e)
        {
            if (e.pointerId != pid) return;
            pid = int.MinValue;
            g.joyX = 0f; g.joyY = 0f;
            knob.anchoredPosition = Vector2.zero;
        }

        private void OnDisable()
        {
            pid = int.MinValue;
            if (g != null) { g.joyX = 0f; g.joyY = 0f; }
            if (knob != null) knob.anchoredPosition = Vector2.zero;
        }

        private void Move(PointerEventData e)
        {
            Vector2 loc;
            RectTransformUtility.ScreenPointToLocalPointInRectangle(box, e.position, e.pressEventCamera, out loc);
            float r = box.rect.width * 0.5f;
            Vector2 n = loc / Mathf.Max(1f, r);
            if (n.magnitude > 1f) n.Normalize();
            g.joyX = n.x;
            g.joyY = -n.y; // Unity UI +Y is Up, JS joyY -1 is Forward(Up)
            knob.anchoredPosition = n * (r * 0.5f);
        }
    }

    internal sealed class HoldDragLookHandler : MonoBehaviour, IPointerDownHandler, IDragHandler, IPointerUpHandler
    {
        private RimbaGame g;
        private RectTransform rt;
        private bool isAct;
        private int pid = int.MinValue;
        private Vector2 startScreen, lastScreen, restPos;
        private bool moving;

        public void Init(RimbaGame game, RectTransform r, bool act) { g = game; rt = r; isAct = act; restPos = r.anchoredPosition; }

        public void OnPointerDown(PointerEventData e)
        {
            pid = e.pointerId;
            startScreen = lastScreen = e.position;
            restPos = rt.anchoredPosition;
            moving = false;
            if (isAct) g.ActionDown(); else g.Jump();
        }

        public void OnDrag(PointerEventData e)
        {
            if (e.pointerId != pid) return;
            string hid = g.Inv.HeldId();
            bool ok = string.IsNullOrEmpty(hid) || hid == "kapak" || hid == "beliung" || hid == "pedang" || hid == "pedangB";
            if (!ok) { ResetVisual(); return; }
            if (!moving && Vector2.Distance(e.position, startScreen) < 6f) return;
            moving = true; g.aimHeld = true;
            Vector2 d = e.position - lastScreen;
            lastScreen = e.position;
            g.Yaw += d.x * 0.006f * g.Settings.sens;
            g.Pitch = RM.Clamp(g.Pitch - d.y * 0.004f * g.Settings.sens, -0.95f, 1.2f);
            Vector2 off = e.position - startScreen;
            if (off.magnitude > 70f) off = off.normalized * 70f;
            rt.anchoredPosition = restPos + off;
        }

        public void OnPointerUp(PointerEventData e)
        {
            if (e.pointerId != pid) return;
            pid = int.MinValue;
            if (isAct) g.ActionUp();
            ResetVisual();
        }

        private void OnDisable()
        {
            if (isAct && g != null) g.ActionUp();
            if (rt != null && moving) ResetVisual();
            pid = int.MinValue;
        }

        private void ResetVisual()
        {
            moving = false;
            if (g != null) g.aimHeld = false;
            if (rt != null) rt.anchoredPosition = restPos;
        }
    }

    internal sealed class PointerDownBtn : MonoBehaviour, IPointerDownHandler
    {
        public Action onDown;
        public void OnPointerDown(PointerEventData e) { onDown?.Invoke(); }
    }

    internal sealed class HoldBoolHandler : MonoBehaviour, IPointerDownHandler, IPointerUpHandler
    {
        public Action<bool> onHold;
        public void OnPointerDown(PointerEventData e) { onHold?.Invoke(true); }
        public void OnPointerUp(PointerEventData e) { onHold?.Invoke(false); }
        private void OnDisable() { onHold?.Invoke(false); }
    }

    internal sealed class WheelDragHandler : MonoBehaviour, IPointerDownHandler, IDragHandler, IPointerUpHandler
    {
        private RimbaGame g;
        private RectTransform rt;
        private int pid = int.MinValue;
        private float a0, baseA;

        public void Init(RimbaGame game, RectTransform r) { g = game; rt = r; }

        public void OnPointerDown(PointerEventData e)
        {
            pid = e.pointerId;
            a0 = Ang(e);
            baseA = g.Boats.wheelAngle;
            g.SetWheel(baseA);
        }

        public void OnDrag(PointerEventData e)
        {
            if (e.pointerId != pid) return;
            float d = RM.WrapAngle(Ang(e) - a0);
            g.SetWheel(baseA - d); // clockwise pointer turn steers positive
        }

        public void OnPointerUp(PointerEventData e)
        {
            if (e.pointerId != pid) return;
            pid = int.MinValue;
            g.ReleaseWheel();
        }

        private void OnDisable()
        {
            pid = int.MinValue;
            if (g != null) g.ReleaseWheel();
        }

        private float Ang(PointerEventData e)
        {
            Vector2 loc;
            RectTransformUtility.ScreenPointToLocalPointInRectangle(rt, e.position, e.pressEventCamera, out loc);
            return Mathf.Atan2(loc.y, loc.x);
        }
    }

    internal sealed class ThrottleDragHandler : MonoBehaviour, IPointerDownHandler, IDragHandler
    {
        private RimbaGame g;
        private RectTransform rt;
        public void Init(RimbaGame game, RectTransform r) { g = game; rt = r; }
        public void OnPointerDown(PointerEventData e) { Set(e); }
        public void OnDrag(PointerEventData e) { Set(e); }
        private void Set(PointerEventData e)
        {
            Vector2 loc;
            RectTransformUtility.ScreenPointToLocalPointInRectangle(rt, e.position, e.pressEventCamera, out loc);
            float h = rt.rect.height;
            float pad = 18f;
            float f = RM.Clamp01((loc.y + h * 0.5f - pad) / Mathf.Max(1f, h - pad * 2f));
            float v = f * 1.4f - 0.4f;
            if (Mathf.Abs(v) < 0.07f) v = 0f;
            g.SetThrottle(v);
        }
    }
}
