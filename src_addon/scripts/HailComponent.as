package
{
   import Shared.AS3.Data.BSUIDataManager;
   import flash.display.Bitmap;
   import flash.display.BitmapData;
   import flash.display.DisplayObject;
   import flash.display.Graphics;
   import flash.display.Loader;
   import flash.display.MovieClip;
   import flash.display.Sprite;
   import flash.events.Event;
   import flash.events.MouseEvent;
   import flash.events.IOErrorEvent;
   import flash.geom.Matrix;
   import flash.geom.Rectangle;
   import flash.geom.Point;
   import flash.net.URLRequest;
   import flash.utils.getQualifiedClassName;

   // ==========================================================================
   // terminaladdon.swf (Terminal-Redesign) - eigene Datei, ueberschreibt nichts.
   // Huelle wie terminalcover.swf (Kopie von hailcomponent.swf, FFDec legt keine neuen Klassen an).
   // Die Bridge laedt sie als Kind in das Menue (Datenmenue, Missionen, Powers); die Fensterschicht, die
   // frueher der Traeger (ButtonBar_mc) in der Vanilla-SWF trug, laeuft jetzt hier. Die Bridge-Funktionen
   // (TerminalBridgeBg/Log/Quick) haengen weiter an ButtonBar_mc des Menues.
   // ==========================================================================
   [Embed(source="/_assets/assets.swf", symbol="symbol14")]
   public dynamic class HailComponent extends MovieClip
   {

      public var pointer_mc:MovieClip;

      public var circle_mc:MovieClip;

      public var circle3d_mc:MovieClip;

      public var circlex3d_mc:MovieClip;

      public var cross_mc:MovieClip;

      // ======================================================================
      // Fenster-Schicht: Terminal als Bildschirm im Rahmen (Terminal-Redesign)
      // Die Wurzel wird verkleinert. Alles liegt in Bildschirmkoordinaten
      // (1920 x 1080): _wBack hinter dem Inhalt (Hintergrund), _wFront ueber
      // dem Inhalt (deckt alles ausserhalb des Bildschirms ab und zeichnet
      // den Rahmen). Masken wirken in dieser Scaleform-Version nicht;
      // ueberlappende Rechtecke nie in EINER Fuellung zeichnen (Even-Odd).
      // ======================================================================
      private static const W_S:Number = 0.7708;

      private static const W_OX:Number = 220;

      private static const W_OY:Number = 92;

      private static const W_CX:Number = 220;

      private static const W_CY:Number = 92;

      // the terminal (GenesisTerminalMenu) sits 7.7 px further left and 10.6 px lower than the other menus
      private static const W_CX_GEN:Number = 212.3;

      private static const W_CY_GEN:Number = 102.6;

      private static const W_DY:Number = 18;

      private static const W_NAVY:uint = 660001;

      private static const W_BODY:uint = 7237490;

      private static const W_LIGHT:uint = 11119276;

      private static const W_EDGE:uint = 4868942;

      private static const W_RECESS:uint = 8224385;

      private static const W_RIM:uint = 10527139;
      
      private static const W_NOTCH:uint = 5526874;


      private static const W_TAB:uint = 10198174;

      private static const W_TAB_E:uint = 6053216;

      private static const W_LBL_D:uint = 3684924;

      private static const W_LBL_L:uint = 10856104;

      private static const W_LED:uint = 6273206;

      private static const W_LED_E:uint = 11920608;

      private static const W_XL:Number = 160;

      private static const W_XR:Number = 1760;

      private static const W_YT:Number = 36;

      private static const W_YB:Number = 1008;

      private static const W_CH:Number = 44;

      private var _wBack:Sprite = null;

      private var _wCover:Sprite = null;

      private var _wCloseN:int = -1;

      // Schnelltaste der Bridge (F1-F4/F19): Untermenue, das gleich nach dem Oeffnen gewaehlt wird
      private var _wQuick:String = "";

      private var _wQuickDone:Boolean = false;

      // von _wQuickHide versteckt (nur was sichtbar war), fuer die Rueckkehr ins Datenmenue
      private var _wQuickHidden:Array = [];

      private var _wBgN:int = 0;

      private var _wBgState:int = 0;

      private var _wBgLoader:Loader = null;
      private var _wBgName:String = "";

      // the live world is around the tablet (nothing may be painted there), darkened by _wLiveDim (0..1)
      private var _wLive:Boolean = false;

      private var _wLiveDim:Number = 0;

      private var _wSplashClipped:Boolean = false;

      private var _wFront:Sprite = null;

      private function _wRect(param1:Graphics, param2:uint, param3:Number, param4:Number, param5:Number, param6:Number) : void
      {
         param1.beginFill(param2,1);
         param1.drawRect(param3,param4,param5,param6);
         param1.endFill();
      }

      private function _wPoly(param1:Graphics, param2:uint, param3:Number, param4:Array) : void
      {
         var i:int = 2;
         param1.beginFill(param2,param3);
         param1.moveTo(param4[0],param4[1]);
         while(i < param4.length)
         {
            param1.lineTo(param4[i],param4[i + 1]);
            i += 2;
         }
         param1.lineTo(param4[0],param4[1]);
         param1.endFill();
      }

      private function _wCorner(param1:Graphics, param2:Number, param3:Number, param4:Number, param5:Number, param6:Number) : void
      {
         this._wPoly(param1,W_NAVY,1,[param2 - param4 * 3,param3 - param5 * 3,param2 + param4 * param6,param3 - param5 * 3,param2 + param4 * param6,param3,param2,param3 + param5 * param6,param2 - param4 * 3,param3 + param5 * param6]);
      }

      private function _wRing(param1:Graphics, param2:uint, param3:Number, param4:Number, param5:Number, param6:Number, param7:Number, param8:Number) : void
      {
         param1.beginFill(param2,1);
         param1.moveTo(param3 + param5 * param8,param4);
         param1.curveTo(param3 + param5 * param8,param4 + param6 * param8 * 0.4142,param3 + param5 * param8 * 0.7071,param4 + param6 * param8 * 0.7071);
         param1.curveTo(param3 + param5 * param8 * 0.4142,param4 + param6 * param8,param3,param4 + param6 * param8);
         param1.lineTo(param3,param4 + param6 * param7);
         param1.curveTo(param3 + param5 * param7 * 0.4142,param4 + param6 * param7,param3 + param5 * param7 * 0.7071,param4 + param6 * param7 * 0.7071);
         param1.curveTo(param3 + param5 * param7,param4 + param6 * param7 * 0.4142,param3 + param5 * param7,param4);
         param1.lineTo(param3 + param5 * param8,param4);
         param1.endFill();
      }
      
      private function _wRound(param1:Graphics, param2:uint, param3:Number, param4:Number, param5:Number, param6:Number, param7:Number) : void
      {
         param1.beginFill(param2,1);
         param1.moveTo(param3,param4);
         param1.lineTo(param3 + param5 * param7,param4);
         param1.curveTo(param3 + param5 * param7 * 0.5858,param4,param3 + param5 * param7 * 0.2929,param4 + param6 * param7 * 0.2929);
         param1.curveTo(param3,param4 + param6 * param7 * 0.5858,param3,param4 + param6 * param7);
         param1.lineTo(param3,param4);
         param1.endFill();
      }
      
      private function _wStroke(param1:Graphics, param2:Number, param3:uint, param4:Number, param5:Number, param6:Number, param7:Array) : void
      {
         var i:int = 2;
         param1.lineStyle(param2,param3,0.95);
         param1.moveTo(param4 + param7[0] * param6,param5 + param7[1] * param6);
         while(i < param7.length)
         {
            param1.lineTo(param4 + param7[i] * param6,param5 + param7[i + 1] * param6);
            i += 2;
         }
         param1.moveTo(0,0);
         param1.lineStyle(0,0,0);
         param1.moveTo(0,0);
      }

      private function _wGlyph(param1:Graphics, param2:String, param3:Number, param4:Number, param5:Number) : void
      {
         var th:Number = 3;
         if(param2 == "S")
         {
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[8,2,6,0,2,0,0,2,0,4,2,6,6,6,8,8,8,10,6,12,2,12,0,10]);
         }
         else if(param2 == "T")
         {
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[0,0,8,0]);
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[4,0,4,12]);
         }
         else if(param2 == "A")
         {
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[0,12,4,0,8,12]);
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[1.5,8,6.5,8]);
         }
         else if(param2 == "R")
         {
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[0,12,0,0,6,0,8,2,8,5,6,7,0,7]);
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[5,7,8,12]);
         }
         else if(param2 == "W")
         {
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[0,0,2,12,4,5,6,12,8,0]);
         }
         else if(param2 == "E")
         {
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[8,0,0,0,0,12,8,12]);
            this._wStroke(param1,th,W_LBL_D,param3,param4,param5,[0,6,7,6]);
         }
      }

      private function _wLabel(param1:Graphics) : void
      {
         var word:String = "STARWARE";
         var i:int = 0;
         var x0:Number = 852;
         var y0:Number = 957;
         while(i < word.length)
         {
            this._wGlyph(param1,word.charAt(i),x0 + i * 19 + 1,y0 + 1,1.5);
            i++;
         }
         i = 0;
         while(i < word.length)
         {
            this._wGlyph(param1,word.charAt(i),x0 + i * 19,y0,1.5);
            i++;
         }
         param1.lineStyle(2,W_LED_E,1);
         param1.beginFill(W_LED,1);
         param1.drawRoundRect(1030,956,52,18,18,18);
         param1.endFill();
         param1.lineStyle(0,0,0);
      }

      private function _wInit() : void
      {
         var g:Graphics = null;
         var bg:String = "";
         this._wBack = new Sprite();
         this._wFront = new Sprite();
         this._wCover = new Sprite();
         if(this._br.TerminalBridgeBg != null)
         {
            // "live" or "live:<percent>"
            bg = String(this._br.TerminalBridgeBg());
            this._wLive = bg.indexOf("live") == 0;
            this._wLiveDim = bg.indexOf("live:") == 0 ? Number(bg.substr(5)) / 100 : 0;
         }
         g = this._wBack.graphics;
         if(this._wLive && this._wWorld)
         {
            // only the screen of the tablet
            this._wRect(g,W_NAVY,W_OX - 4,W_OY + W_DY - 4,1488,840);
         }
         else if(this._wWorld)
         {
            // Welt-Terminal: Navy hinter dem Inhalt, das Weltbild kommt darueber (_wBgLoaded)
            g.beginFill(W_NAVY,1);
            g.drawRect(-1000,0,3920,1080);
            g.endFill();
         }
         g = this._wFront.graphics;
         this._wPoly(g,W_BODY,1,[W_XL + W_CH,W_YT,W_XR - W_CH,W_YT,W_XR,W_YT + W_CH,W_XR,W_OY,W_XL,W_OY,W_XL,W_YT + W_CH]);
         this._wPoly(g,W_BODY,1,[W_XL,W_OY + 832,W_XR,W_OY + 832,W_XR,W_YB - W_CH,W_XR - W_CH,W_YB,W_XL + W_CH,W_YB,W_XL,W_YB - W_CH]);
         this._wPoly(g,W_BODY,1,[W_XL,W_YT + W_CH,W_XL + W_CH,W_YT,W_OX,W_YT,W_OX,W_YB,W_XL + W_CH,W_YB,W_XL,W_YB - W_CH]);
         this._wPoly(g,W_BODY,1,[W_OX + 1480,W_YT,W_XR - W_CH,W_YT,W_XR,W_YT + W_CH,W_XR,W_YB - W_CH,W_XR - W_CH,W_YB,W_OX + 1480,W_YB]);
         g.lineStyle(2,W_LIGHT,0.9);
         g.moveTo(W_XL + W_CH,W_YT + 1);
         g.lineTo(W_XR - W_CH,W_YT + 1);
         g.moveTo(W_XL + 1,W_YT + W_CH);
         g.lineTo(W_XL + 1,W_YB - W_CH);
         g.lineStyle(2,W_EDGE,0.9);
         g.moveTo(W_XL + W_CH,W_YB - 1);
         g.lineTo(W_XR - W_CH,W_YB - 1);
         g.moveTo(W_XR - 1,W_YT + W_CH);
         g.lineTo(W_XR - 1,W_YB - W_CH);
         g.lineStyle(0,0,0);
         this._wPoly(g,W_NOTCH,1,[300,1008,330,972,612,972,642,1008]);
         this._wPoly(g,W_NOTCH,1,[1278,1008,1308,972,1590,972,1620,1008]);
         this._wRect(g,W_NOTCH,W_XL,158,30,291);
         this._wRect(g,W_NOTCH,W_XR - 30,158,30,291);
         this._wLabel(g);
         this._wRound(g,W_BODY,W_OX,W_OY,1,1,16);
         this._wRound(g,W_BODY,W_OX + 1480,W_OY,-1,1,16);
         this._wRound(g,W_BODY,W_OX,W_OY + 832,1,-1,16);
         this._wRound(g,W_BODY,W_OX + 1480,W_OY + 832,-1,-1,16);
         this._wRing(g,1712164,W_OX + 16,W_OY + 16,-1,-1,16,18);
         this._wRing(g,1712164,W_OX + 1464,W_OY + 16,1,-1,16,18);
         this._wRing(g,1712164,W_OX + 16,W_OY + 816,-1,1,16,18);
         this._wRing(g,1712164,W_OX + 1464,W_OY + 816,1,1,16,18);
         this._wRing(g,W_RIM,W_OX + 16,W_OY + 16,-1,-1,18,21);
         this._wRing(g,W_RIM,W_OX + 1464,W_OY + 16,1,-1,18,21);
         this._wRing(g,W_RIM,W_OX + 16,W_OY + 816,-1,1,18,21);
         this._wRing(g,W_RIM,W_OX + 1464,W_OY + 816,1,1,18,21);
         this._wRect(g,1712164,W_OX + 16,W_OY - 2,1448,2);
         this._wRect(g,1712164,W_OX + 16,W_OY + 832,1448,2);
         this._wRect(g,1712164,W_OX - 2,W_OY + 16,2,800);
         this._wRect(g,1712164,W_OX + 1480,W_OY + 16,2,800);
         this._wRect(g,W_RIM,W_OX + 16,W_OY - 5,1448,3);
         this._wRect(g,W_RIM,W_OX + 16,W_OY + 834,1448,3);
         this._wRect(g,W_RIM,W_OX - 5,W_OY + 16,3,800);
         this._wRect(g,W_RIM,W_OX + 1482,W_OY + 16,3,800);
         _h.addChildAt(this._wBack,0);
         _h.addChild(this._wCover);
         this._wDrawCover(null);
         _h.addChild(this._wFront);
         this._wApply();
         addEventListener(Event.ENTER_FRAME,this._wFrame);
      }

      // World picture around the frame, drawn as four overlapping rectangles. Every seam lies under the opaque frame
      // body (the hole is the opening plus 4 px of frame body on every side), so no anti-aliased hairline is visible.
      private function _wDrawCover(param1:BitmapData) : void
      {
         var g:Graphics = this._wCover.graphics;
         var m:Matrix = null;
         var r:Array = null;
         var i:int = 0;
         var xl:Number = W_OX - 4;
         var xr:Number = W_OX + 1480 + 4;
         var yt:Number = W_OY - 4;
         var yb:Number = W_OY + 832 + 4;
         var y0:Number = - W_DY;
         var y1:Number = 1080 + W_DY;
         var wx0:Number = this._wWx0();
         var wx1:Number = this._wWx1();
         g.clear();
         if(this._wLive)
         {
            if(this._wLiveDim > 0)
            {
               // everything outside the tablet in two halves that do not overlap: translucent areas would add up
               this._wPoly(g,0,this._wLiveDim,[wx0,y0,wx1,y0,wx1,540,W_XR,540,W_XR,W_YT + W_CH,W_XR - W_CH,W_YT,W_XL + W_CH,W_YT,W_XL,W_YT + W_CH,W_XL,540,wx0,540]);
               this._wPoly(g,0,this._wLiveDim,[wx0,y1,wx1,y1,wx1,540,W_XR,540,W_XR,W_YB - W_CH,W_XR - W_CH,W_YB,W_XL + W_CH,W_YB,W_XL,W_YB - W_CH,W_XL,540,wx0,540]);
            }
            return;
         }
         if(param1 != null)
         {
            m = new Matrix();
            m.scale((wx1 - wx0) / param1.width,1080 / param1.height);
            m.tx = wx0;
            m.ty = -W_DY;
         }
         r = [[wx0,y0,wx1 - wx0,yt - y0],[wx0,yb,wx1 - wx0,y1 - yb],[wx0,y0,xl - wx0,y1 - y0],[xr,y0,wx1 - xr,y1 - y0]];
         while(i < 4)
         {
            if(param1 != null)
            {
               g.beginBitmapFill(param1,m,false,true);
            }
            else
            {
               g.beginFill(W_NAVY,1);
            }
            g.drawRect(r[i][0],r[i][1],r[i][2],r[i][3]);
            g.endFill();
            i++;
         }
      }

      public function _wCloseStart() : void
      {
         this._wCloseN = 0;
      }

      private function _wCloseTick() : void
      {
         var k:Number = 0;
         var i:int = 0;
         if(this._wCloseN < 0)
         {
            return;
         }
         ++this._wCloseN;
         if(this._wLive)
         {
            this._h.alpha = 1 - Math.max(0,Math.min(1,(this._wCloseN - 8) / 10));
            return;
         }
         if(this._wCloseN >= 14)
         {
            i = 0;
            while(i < _h.numChildren)
            {
               if(_h.getChildAt(i) != this._wBack)
               {
                  _h.getChildAt(i).visible = false;
               }
               i++;
            }
         }
         k = Math.max(0,Math.min(1,(this._wCloseN - 12) / 8));
         this._wBack.alpha = 1 - k;
      }

      private function _wFrame(param1:Event) : void
      {
         var k:int = 0;
         while(k < this.numChildren)
         {
            if(this.getChildAt(k).visible)
            {
               this.getChildAt(k).visible = false;
            }
            k++;
         }
         this._wApply();
         this._wBgTick();
         if(this._wCloseDefer > 0)
         {
            this._wCloseDefer = 0;
            this._h.dispatchEvent(new Event("onCloseAnimComplete"));
            this._h.visible = false;
            this._wLg("closed (deferred) at frame " + this._h.currentFrame);
         }
         this._wLabelTick();
         this._wCloseTick();
         if(this._wBoard)
         {
            this._wMbFadeTick();
         }
         if(this._wGenesis)
         {
            this._wGenTick();
         }
         if(this._wResearch)
         {
            this._wResCloseTick();
            this._wModelTick();
            this._wHoleTick();
            this._wTreeTick();
         }
      }

      // ---- Terminal (GenesisTerminalMenu) ----
      // Frueher in der gepatchten genesisterminalmenu.swf: Ausblenden ab PlayCloseAnim (Label Close), Desktop-Knopf
      // ausgeblendet statt nur gesperrt, wenn nur ein Eintrag auf dem Desktop liegt; Zurueck im Kiosk per Maus auf
      // BACK (die Tasten erledigt KioskView.ProcessUserEvent in der Kiosk-Bibliothek).
      private var _wBoard:Boolean = false;

      private var _wGenesis:Boolean = false;

      private function _wGenHook() : void
      {
         try
         {
            if(this._br.BackButton_mc != null)
            {
               // Fangphase am ButtonBar: vor dem CLICK des Knopfs selbst (der ruft onCancelEvent)
               this._br.addEventListener(MouseEvent.CLICK,this._wGenBackClick,true,100);
            }
         }
         catch(e:Error)
         {
            this._wLg("genesis hook error " + e.message);
         }
      }

      private function _wGenBackClick(param1:MouseEvent) : void
      {
         var t:DisplayObject = param1.target as DisplayObject;
         var back:DisplayObject = null;
         var kc:Object = null;
         try
         {
            back = this._br.BackButton_mc as DisplayObject;
            kc = this._h["KioskContainer_mc"];
            if(back == null || kc == null || !kc.visible || kc.Closing)
            {
               return;
            }
            while(t != null && t != back)
            {
               t = t.parent;
            }
            if(t == back && Boolean(kc.KioskView_mc.KvBack()))
            {
               param1.stopImmediatePropagation();
            }
         }
         catch(e:Error)
         {
         }
      }

      private function _wGenTick() : void
      {
         var b:Object = null;
         if(this._wCloseN < 0 && this._h.currentLabel == "Close")
         {
            this._wCloseStart();
            this._wLg("close fade start (label Close)");
         }
         try
         {
            b = this._br.DesktopButton_mc;
            if(b != null && !b.Enabled && b.Visible)
            {
               b.Visible = false;
               this._br.RefreshButtons();
            }
         }
         catch(e:Error)
         {
         }
      }

      // ---- Forschungsmenue ----
      private var _wResearch:Boolean = false;

      // Die 3D-Vorschau wird HINTER dem Film gezeichnet: das Weltbild braucht dort eine Aussparung. Masken wirken in
      // dieser Scaleform-Version nicht, also Fuellung in vier Rechtecken um das Fenster. Kategorieseite = Vanilla
      // blendet Background_mc genau dort aus (categoryPageState ENTER/EXIT).
      private var _wBackBmp:BitmapData = null;

      private var _wHoleKey:String = "?";

      // 3D-Fenster: visible und Farbe 0 ignoriert die Engine (Videos 21-19-02 grau, 21-51-26 dunkel). Ausgeblendet
      // wird ueber eine Maske weit ausserhalb des Bildes. 0 = maskiert bis zur ersten Kategorieseite, 1 = frei,
      // 2 = beim Schliessen hart weg
      private var _wModelState:int = 0;

      private var _wModelMask:MovieClip = null;

      private function _wModelTick() : void
      {
         var bg:DisplayObject = null;
         if(this._wModelState != 0 || this._wBgState != 2)
         {
            return;
         }
         try
         {
            bg = this._h["Background_mc"] as DisplayObject;
         }
         catch(e:Error)
         {
            bg = null;
         }
         if(bg != null && !bg.visible)
         {
            this._wModelState = 1;
            this._wModelShow(true);
         }
      }

      private static const W_RES_FADE:int = 8;

      private var _wFadeTop:Sprite = null;

      // 1 = the data menu's close report goes out in the next frame (previews hidden first)
      private var _wCloseDefer:int = 0;

      // Schliessen: das Weltbild obenauf einblenden (alpha der Huelle zeigt Ebenen einzeln: Kasten, Linie ueber dem Rahmen)
      private function _wFadeStep(param1:int) : void
      {
         var m:Matrix = null;
         if(this._wFadeTop == null && this._wBackBmp != null)
         {
            m = new Matrix();
            m.scale((this._wWx1() - this._wWx0()) / this._wBackBmp.width,1080 / this._wBackBmp.height);
            m.tx = this._wWx0();
            this._wFadeTop = new Sprite();
            this._wFadeTop.mouseEnabled = false;
            this._wFadeTop.graphics.beginBitmapFill(this._wBackBmp,m,false,true);
            this._wFadeTop.graphics.drawRect(this._wWx0(),0,this._wWx1() - this._wWx0(),1080);
            this._wFadeTop.graphics.endFill();
            this._h.addChild(this._wFadeTop);
            this._wApply();
         }
         if(this._wFadeTop != null)
         {
            this._wFadeTop.alpha = Math.min(1,param1 / W_RES_FADE);
         }
         else
         {
            this._h.alpha = Math.max(0,1 - param1 / W_RES_FADE);
         }
      }

      // -1 = offen, 0..W_RES_FADE = Ausblenden laeuft, > W_RES_FADE = Ereignis weitergegeben
      private var _wResCloseN:int = -1;

      // Missionboard: Vanilla schliesst sofort (CloseMenu im privaten onCancelEvent). Die Bridge haelt die
      // Schliessnachricht an (TerminalBridgeFade() = "1"), hier blendet das Terminal aus, dann geht sie weiter.
      private var _wMbFadeN:int = -1;

      private static const W_MB_REV_FROM:int = 29;

      // Missionboard-Ausblenden: Bild 1..W_MB_FADE1 Terminal -> Weltbild, danach bis W_RES_FADE Weltbild -> Welt
      private static const W_MB_FADE1:int = 4;

      private static const W_MB_REV_TO:int = 23;

      private var _wMbRevF:int = 0;

      private function _wMbFadeTick() : void
      {
         if(this._br.TerminalBridgeFade == null)
         {
            return;
         }
         if(this._wMbFadeN < 0)
         {
            if(String(this._br.TerminalBridgeFade()) == "1")
            {
               this._wMbFadeN = 0;
               this._wMbRevF = W_MB_REV_FROM;
               this._wLg("close reverse start from frame " + this._h.currentFrame + " lbl=" + this._h.currentLabel);
            }
            return;
         }
         if(this._wMbRevF > W_MB_REV_TO)
         {
            this._wMbRevF = Math.max(W_MB_REV_TO,this._wMbRevF - 1);
            this._h.gotoAndStop(this._wMbRevF);
            if(this._wMbRevF == W_MB_REV_TO)
            {
               this._wLg("close reverse done, fade start");
            }
            return;
         }
         if(this._wMbFadeN > W_RES_FADE)
         {
            return;
         }
         ++this._wMbFadeN;
         if(this._wMbFadeN <= W_MB_FADE1)
         {
            this._wFadeStep(Math.ceil(this._wMbFadeN * W_RES_FADE / W_MB_FADE1));
         }
         else if(this._wFadeTop != null)
         {
            if(this._wMbFadeN == W_MB_FADE1 + 1)
            {
               // nur noch das Weltbild: Ebenen darunter aus, dann die Huelle ausblenden
               var i:int = 0;
               while(i < this._h.numChildren)
               {
                  if(this._h.getChildAt(i) != this._wFadeTop)
                  {
                     this._h.getChildAt(i).visible = false;
                  }
                  i++;
               }
            }
            this._h.alpha = Math.max(0,1 - (this._wMbFadeN - W_MB_FADE1) / (W_RES_FADE - W_MB_FADE1));
         }
         else
         {
            this._wFadeStep(this._wMbFadeN);
         }
         if(this._wMbFadeN > W_RES_FADE)
         {
            this._wLg("close fade done" + (this._wFadeTop != null ? " (picture)" : " (alpha)"));
            this._br.TerminalBridgeFade("done");
         }
      }

      private function _wResClose(param1:Event) : void
      {
         if(this._wResCloseN > W_RES_FADE)
         {
            return;
         }
         param1.stopImmediatePropagation();
         if(this._wResCloseN < 0)
         {
            this._wResCloseN = 0;
            this._wModelState = 2;
            this._wModelShow(false);
            try
            {
               this._h["CategoryPage_mc"]["ModelBounds_mc"].visible = false;
            }
            catch(e:Error)
            {
            }
            this._wLg("close fade start");
         }
      }

      private function _wResCloseTick() : void
      {
         if(this._wResCloseN < 0 || this._wResCloseN > W_RES_FADE)
         {
            return;
         }
         ++this._wResCloseN;
         this._wFadeStep(this._wResCloseN);
         if(this._wResCloseN > W_RES_FADE)
         {
            this._wLg("close fade done" + (this._wFadeTop != null ? " (picture)" : " (alpha)"));
            this._h.dispatchEvent(new Event("CloseMenuAnimComplete",true,true));
         }
      }

      private function _wModelShow(param1:Boolean) : void
      {
         var mc:Object = null;
         if(!this._wResearch)
         {
            return;
         }
         try
         {
            mc = this._h["CategoryPage_mc"] != null ? this._h["CategoryPage_mc"]["ModelBounds_mc"] : null;
            if(mc == null)
            {
               this._wLg("model mask: no rect");
               return;
            }
            if(param1)
            {
               mc.SetMask(null);
            }
            else
            {
               if(this._wModelMask == null)
               {
                  this._wModelMask = new MovieClip();
                  this._wModelMask.graphics.beginFill(0,0);
                  this._wModelMask.graphics.drawRect(-20000,-20000,1,1);
                  this._wModelMask.graphics.endFill();
               }
               mc.SetMask(this._wModelMask);
            }
            this._wLg("model mask " + (param1 ? "off (rect shown)" : "on (rect hidden)"));
         }
         catch(e:Error)
         {
            this._wLg("model mask error " + e.message);
         }
      }

      // Ultrawide (21:9): left / right edge of the whole screen in the coordinates of _wBack / _wCover (never narrower than 0..1920).
      // The world picture is a capture of the whole window, so it is stretched over this width instead of 1920.
      // Width of the whole screen in the coordinates of _wBack / _wCover (never narrower than 1920). Ultrawide (Nexus 12.12.):
      // the stage origin is the left edge of the centred 16:9 movie, not of the screen - the picture drawn from 0 sat half the
      // extra width too far right. So the width is measured and laid symmetrically around the layout centre (x 960).
      private function _wWw() : Number
      {
         var a:Point = null;
         var b:Point = null;
         try
         {
            if(stage != null && this._wBack != null)
            {
               a = this._wBack.globalToLocal(new Point(0,0));
               b = this._wBack.globalToLocal(new Point(stage.stageWidth,0));
               return Math.max(1920,b.x - a.x);
            }
         }
         catch(e:Error)
         {
         }
         return 1920;
      }

      private function _wWx0() : Number
      {
         return 960 - this._wWw() / 2;
      }

      private function _wWx1() : Number
      {
         return 960 + this._wWw() / 2;
      }

      private function _wBackRect(param1:Graphics, param2:Matrix, param3:Number, param4:Number, param5:Number, param6:Number) : void
      {
         if(this._wBackBmp != null)
         {
            param1.beginBitmapFill(this._wBackBmp,param2,false,true);
         }
         else
         {
            param1.beginFill(W_NAVY,1);
         }
         param1.drawRect(param3,param4,param5,param6);
         param1.endFill();
      }

      private function _wHoleTick() : void
      {
         var mc:DisplayObject = null;
         var bg:DisplayObject = null;
         var r:Rectangle = null;
         var g:Graphics = null;
         var m:Matrix = null;
         var l:Number = 0;
         var t:Number = 0;
         var w:Number = 0;
         var b:Number = 0;
         var key:String = "";
         if(this._wBack == null)
         {
            return;
         }
         try
         {
            mc = this._h["CategoryPage_mc"] != null ? this._h["CategoryPage_mc"]["ModelBounds_mc"] as DisplayObject : null;
            bg = this._h["Background_mc"] as DisplayObject;
         }
         catch(e:Error)
         {
            mc = null;
         }
         if(this._wCloseN < 0 && this._wResCloseN < 0 && mc != null && mc.visible && bg != null && !bg.visible)
         {
            r = mc.getBounds(this._wBack);
            l = Math.floor(r.left);
            t = Math.floor(r.top);
            w = Math.ceil(r.right);
            b = Math.ceil(r.bottom);
            key = l + "," + t + "," + w + "," + b;
         }
         if(key == this._wHoleKey)
         {
            return;
         }
         this._wHoleKey = key;
         this._wLg("hole " + (key == "" ? "off" : key));
         g = this._wBack.graphics;
         g.clear();
         // the area behind the content: the whole width, or only the screen of the tablet with the live world
         var wx0:Number = this._wLive ? W_OX - 4 : this._wWx0();
         var wx1:Number = this._wLive ? W_OX + 1484 : this._wWx1();
         var wy0:Number = this._wLive ? W_OY + W_DY - 4 : 0;
         var wy1:Number = this._wLive ? W_OY + W_DY + 836 : 1080;
         if(this._wLive)
         {
            l = Math.max(wx0,Math.min(wx1,l));
            t = Math.max(wy0,Math.min(wy1,t));
            w = Math.max(wx0,Math.min(wx1,w));
            b = Math.max(wy0,Math.min(wy1,b));
         }
         if(this._wBackBmp != null)
         {
            m = new Matrix();
            m.scale((wx1 - wx0) / this._wBackBmp.width,1080 / this._wBackBmp.height);
            m.tx = wx0;
         }
         if(key == "")
         {
            this._wBackRect(g,m,wx0,wy0,wx1 - wx0,wy1 - wy0);
            return;
         }
         this._wBackRect(g,m,wx0,wy0,wx1 - wx0,t - wy0);
         this._wBackRect(g,m,wx0,b,wx1 - wx0,wy1 - b);
         this._wBackRect(g,m,wx0,t,l - wx0,b - t);
         this._wBackRect(g,m,w,t,wx1 - w,b - t);
      }

      // Lange Liste im Research Tree (nur senkrechter Baum; _lrg ist waagerecht): Zeilen flacher, damit sie im Rahmen
      // bleibt, Schrift in Originalhoehe. Platz ab Oberkante des Hauptprojekts: 460 Einheiten (Screenshot), Abstand 46
      // (ResearchTree._linkedSectionSpacing).
      private static const W_TREE_MAX:Number = 460;

      private static const W_TREE_GAP:Number = 46;

      private function _wTreeTick() : void
      {
         try
         {
            if(this._h["CategoryPage_mc"] != null)
            {
               this._wTreeFit(this._h["CategoryPage_mc"]["ResearchTree_mc"]);
            }
            if(this._h["ProjectPage_mc"] != null)
            {
               this._wTreeFit(this._h["ProjectPage_mc"]["ResearchTree_mc"]);
            }
         }
         catch(e:Error)
         {
         }
      }

      private function _wTreeFit(param1:Object) : void
      {
         var list:Object = null;
         var main:Object = null;
         var arrow:Object = null;
         var s0:Number = 1;
         var nat:Number = 0;
         var avail:Number = 0;
         var s:Number = 1;
         var y:Number = 0;
         var i:int = 0;
         var c:Object = null;
         if(param1 == null || !param1.visible)
         {
            return;
         }
         list = param1.LinkedProjectsList_mc;
         main = param1.MainProject_mc;
         arrow = param1.Arrow_mc;
         if(list == null || main == null)
         {
            return;
         }
         // waagerecht (_lrg): Liste und Hauptprojekt nebeneinander
         if(!(list.y >= main.y + main.height - 2 || main.y >= list.y + list.height - 2))
         {
            return;
         }
         s0 = list.scaleY > 0 ? Number(list.scaleY) : 1;
         nat = list.height / s0;
         avail = W_TREE_MAX - main.height - W_TREE_GAP;
         if(int(list.entryCount) > 0 && nat > avail && avail > 0)
         {
            s = avail / nat;
         }
         if(Math.abs(list.scaleY - s) > 0.001)
         {
            list.scaleY = s;
            this._wLg("tree scale " + Math.round(s * 1000) / 1000 + " entries=" + list.entryCount);
         }
         // Liste ueber dem Hauptprojekt: Pfeil und Hauptprojekt an die flachere Liste
         if(main.y > list.y)
         {
            y = list.y + list.height + W_TREE_GAP;
            if(Math.abs(main.y - y) > 0.5)
            {
               main.y = y;
               if(arrow != null)
               {
                  arrow.y = list.y + list.height + (W_TREE_GAP - arrow.height) / 2;
               }
            }
         }
         while(i < int(list.totalEntryClips))
         {
            c = list.GetClipByIndex(i);
            if(c != null)
            {
               this._wKeepClip(c.Name_mc as DisplayObject,s);
               this._wKeepClip(c.Progress_mc as DisplayObject,s);
            }
            i++;
         }
      }

      private function _wKeepClip(param1:DisplayObject, param2:Number) : void
      {
         var r:Rectangle = null;
         var cy:Number = 0;
         if(param1 == null || param1.parent == null || Math.abs(param1.scaleY - 1 / param2) < 0.001)
         {
            return;
         }
         r = param1.getBounds(param1.parent);
         cy = r.y + r.height / 2;
         param1.scaleY = 1 / param2;
         r = param1.getBounds(param1.parent);
         param1.y += cy - (r.y + r.height / 2);
      }

      private function _wBgDone() : void
      {
         this._wLg("done n=" + this._wBgN + " from st=" + this._wBgState);
         if(!this._wTransient && this._wBlack != null && this._wBlack.parent != null)
         {
            this._wBlack.parent.removeChild(this._wBlack);
         }
         this._wBgState = 2;
         _h.alpha = 1;
         if(this._wQuick != "" && !this._wQuickDone)
         {
            this._wQuickSelect();
         }
      }

      // wie ein Klick im Datenmenue (DataMenu.as: onInventorySubMenuSelected usw.)
      private function _wQuickSelect() : void
      {
         this._wQuickDone = true;
         this._wLg("quick: " + this._wQuick);
         switch(this._wQuick)
         {
            case "Missions":
               BSUIDataManager.dispatchEvent(new Event("DataMenu_Missions",true));
               break;
            case "Inventory":
               BSUIDataManager.dispatchEvent(new Event("DataMenu_SelectedInventoryMenu"));
               break;
            case "Ship":
               BSUIDataManager.dispatchEvent(new Event("DataMenu_SelectedShipMenu"));
               break;
            case "Skills":
               BSUIDataManager.dispatchEvent(new Event("DataMenu_SelectedAttributesMenu"));
               break;
            case "Powers":
               BSUIDataManager.dispatchEvent(new Event("DataMenu_SelectedPowersMenu"));
         }
      }

      // Schnelltaste: nur Rahmen und Weltbild zeigen, der Inhalt des Datenmenues bleibt unsichtbar
      private function _wQuickHide() : void
      {
         var i:int = 0;
         var c:DisplayObject = null;
         while(i < _h.numChildren)
         {
            c = _h.getChildAt(i);
            if(c != this._wBack && c != this._wCover && c != this._wFront && c.visible)
            {
               c.visible = false;
               this._wQuickHidden.push(c);
            }
            i++;
         }
         this._wHolders(false);
      }

      private function _wBgTick() : void
      {
         var r:String = null;
         if(this._wBgN < 48 && this._wBgN % 4 == 0)
         {
            this._wLg("n=" + this._wBgN + " st=" + this._wBgState + " a=" + _h.alpha + " fn=" + (this._br.TerminalBridgeBg != null) + " lbl=" + _h.currentLabel + " cov=" + (this._wCover != null && this._wCover.visible));
         }
         this._wBgN += 0;
         if(this._wBgState >= 2)
         {
            return;
         }
         ++this._wBgN;
         if(this._wBgState == 1)
         {
            if(this._wBgN > 120)
            {
               this._wLg("bg load timeout " + this._wBgName);
               this._wBgDone();
            }
            return;
         }
         if(this._br.TerminalBridgeBg == null)
         {
            if(this._wBgN > 30)
            {
               this._wBgDone();
            }
            return;
         }
         r = String(this._br.TerminalBridgeBg());
         if(r == "pending")
         {
            if(this._wWorld)
            {
               _h.alpha = 0;
            }
            if(this._wBgN > 120)
            {
               this._wBgDone();
            }
            return;
         }
         if(this._wLive || r == "" || r == "null" || r == "undefined")
         {
            this._wBgDone();
            return;
         }
         this._wBgState = 1;
         
         this._wBgName = r;
         this._wBgLoader = new Loader();
         this._wBgLoader.contentLoaderInfo.addEventListener(Event.COMPLETE,this._wBgLoaded);
         this._wBgLoader.contentLoaderInfo.addEventListener(IOErrorEvent.IO_ERROR,this._wBgFailed);
         this._wBgLoader.load(new URLRequest("../textures/interface/" + r));
      }

      private function _wBgFailed(param1:Event) : void
      {
         var ie:IOErrorEvent = param1 as IOErrorEvent;
         this._wLg("bg load failed " + this._wBgName + " " + (ie != null ? ie.text : ""));
         this._wBgDone();
      }

      private function _wBgLoaded(param1:Event) : void
      {
         var ld:Loader = this._wBgLoader;
         ld.x = this._wWx0();
         ld.width = this._wWx1() - this._wWx0();
         ld.height = 1080;
         var bm:Bitmap = ld.content as Bitmap;
         // nur Groesse loggen: getPixel auf dem geladenen DDS wirft in Scaleform (13.12.: _wBgDone kam nie, 4 s schwarz)
         this._wLg("bg loaded " + this._wBgName + " " + (bm != null && bm.bitmapData != null ? bm.bitmapData.width + "x" + bm.bitmapData.height : "no bitmap"));
         if(this._wResearch && bm != null && bm.bitmapData != null)
         {
            this._wBackBmp = bm.bitmapData;
            this._wHoleKey = "?";
         }
         else if(this._wWorld)
         {
            this._wBack.addChild(ld);
            if(bm != null && bm.bitmapData != null)
            {
               this._wBackBmp = bm.bitmapData;
            }
         }
         if(bm != null && bm.bitmapData != null)
         {
            this._wDrawCover(bm.bitmapData);
         }
         this._wBgDone();
      }

      // Live world: the vanilla menus have artwork larger than the screen of the tablet. A picture covers it, the live
      // world does not, so it is cut or shrunk here.
      private function _wClipLive() : void
      {
         var host:String = getQualifiedClassName(this._h);
         var c:DisplayObject = null;
         var i:int = 0;
         if(host.indexOf("DataMenu") >= 0)
         {
            c = this._wPart(this._h,"Animated3DReveal_mc");
            if(c != null && (c.x < -50 || c.scaleX > 1.05))
            {
               c.x = 0;
               c.scaleX = 1;
            }
            return;
         }
         if(this._wGenesis)
         {
            // its sweep reaches far above and below the screen
            c = this._wPart(this._h,"SplashScreen_mc");
            if(c != null && !this._wSplashClipped)
            {
               this._wSplashClipped = true;
               c.scrollRect = new Rectangle(- c.x,- c.y,1920,1080);
               c.x = 0;
               c.y = 0;
            }
            return;
         }
         if(this._wResearch)
         {
            this._wClipBlur("ProjectComplete_mc");
            this._wClipBlur("SuddenEvent_mc");
            this._wClipBlur("VolumeSelection_mc");
         }
         while(i < this._h.numChildren)
         {
            c = this._h.getChildAt(i);
            i++;
            if(c == this._wBack || c == this._wCover || c == this._wFront || c == this || c == this._wBlack || c == this._wFadeTop)
            {
               continue;
            }
            if(this._wResearch && c.x < -150)
            {
               c.visible = false;
            }
            else if(this._wBoard)
            {
               this._wClipBar(c);
            }
            else if(host.indexOf("PowersMenu") >= 0)
            {
               this._wShrink(c);
            }
         }
      }

      private function _wPart(param1:Object, param2:String) : DisplayObject
      {
         try
         {
            return param1[param2] as DisplayObject;
         }
         catch(e:Error)
         {
         }
         return null;
      }

      // the blurred backdrop of a research popup
      private function _wClipBlur(param1:String) : void
      {
         var pop:DisplayObject = this._wPart(this._h,param1);
         var blur:DisplayObject = this._wPart(pop,"Blur_mc");
         if(blur != null && blur.scaleX > 1.02)
         {
            blur.scaleX = 1;
            blur.x = - pop.x;
         }
      }

      // the thin bars of the mission board run past both sides
      private function _wClipBar(param1:DisplayObject) : void
      {
         var b:Rectangle = param1.getBounds(this._h);
         var l:Number = Math.max(0,b.left);
         var r:Number = Math.min(1920,b.right);
         if(b.height > 0 && b.height < 80 && (b.left < -70 || b.right > 1990) && r > l)
         {
            param1.scaleX *= (r - l) / b.width;
            param1.x += l - param1.getBounds(this._h).left;
         }
      }

      private function _wShrink(param1:DisplayObject) : void
      {
         var b:Rectangle = param1.getBounds(this._h);
         if(b.width > 2100 || b.height > 1250)
         {
            param1.scaleX *= 1920 / b.width;
            param1.scaleY *= 1080 / b.height;
            b = param1.getBounds(this._h);
            param1.x -= b.left;
            param1.y -= b.top;
         }
      }

      private function _wApply() : void
      {
         var inv:Number = 1 / W_S;
         var cx:Number = this._wGenesis ? W_CX_GEN : W_CX;
         var cy:Number = this._wGenesis ? W_CY_GEN : W_CY;
         _h.scaleX = W_S;
         _h.scaleY = W_S;
         _h.x = cx;
         _h.y = cy + W_DY;
         this._wBack.scaleX = inv;
         this._wBack.scaleY = inv;
         this._wBack.x = - cx * inv;
         this._wBack.y = - (cy + W_DY) * inv;
         this._wCover.scaleX = inv;
         this._wCover.scaleY = inv;
         this._wCover.x = - cx * inv;
         this._wCover.y = - cy * inv;
         this._wFront.scaleX = inv;
         this._wFront.scaleY = inv;
         this._wFront.x = - cx * inv;
         this._wFront.y = - cy * inv;
         if(this._wLive)
         {
            this._wClipLive();
         }
         _h.setChildIndex(this._wBack,0);
         _h.setChildIndex(this._wCover,_h.numChildren - 1);
         _h.setChildIndex(this._wFront,_h.numChildren - 1);
         if(this._wBlack != null && this._wBlack.parent == this._h)
         {
            this._h.setChildIndex(this._wBlack,this._h.numChildren - 1);
         }
         if(this._wFadeTop != null && this._wFadeTop.parent == this._h)
         {
            this._wFadeTop.scaleX = inv;
            this._wFadeTop.scaleY = inv;
            this._wFadeTop.x = this._wBack.x;
            this._wFadeTop.y = this._wBack.y;
            this._h.setChildIndex(this._wFadeTop,this._h.numChildren - 1);
         }
      }


      private var _h:MovieClip = null;

      // Terminal aus der Welt (MissionBoard): ohne Datenmenue davor; bis zum Weltbild alpha 0 (die Welt bleibt
      // sichtbar), Weltbild auch hinter dem Inhalt, keine Datenmenue-Labels
      private var _wWorld:Boolean = false;

      // ButtonBar_mc des Menues: dort haengt die Bridge ihre Funktionen ein
      private var _br:Object = null;

      private function _wLg(param1:String) : void
      {
         if(this._br.TerminalBridgeLog != null)
         {
            this._br.TerminalBridgeLog("DM " + param1);
         }
      }

      private var _wLbl:String = "";

      // Zurueck aus dem Inventar steht die Puppe um ~14 px (2560er Bild) verschoben: das Inventar verschiebt
      // seine 3D-Szene, die Engine behaelt das Renderfenster, bis das Datenmenue neu geoeffnet wird
      // (gemessen 23.10.). Den Puppen-Halter kurz um 1 px anstossen, damit sie es neu liest.
      private var _wNudge:int = 0;

      private var _wNudgeY:Number = 0;

      private function _wNudgeTick() : void
      {
         var holder:Object = null;
         if(this._wNudge <= 0 || this._h == null)
         {
            return;
         }
         this._wNudge--;
         try
         {
            holder = this._h["PlayerPaperDoll_mc"]["PlayerTextureHolder_mc"];
            if(this._wNudge == 8)
            {
               this._wNudgeY = holder.y;
               holder.y = this._wNudgeY + 1;
               this._wLg("doll holder nudged");
            }
            else if(this._wNudge == 4)
            {
               holder.y = this._wNudgeY;
               this._wLg("doll holder back");
            }
         }
         catch(e:Error)
         {
            this._wNudge = 0;
         }
      }

      private var _wBlack:Sprite = null;

      // Schnelltaste (F2/F4...): das Datenmenue ist nur Durchgangsstation, es startet gleich im
      // Zustand CloseShortAnimFast. Dann bleibt es unter dem schwarzen Deckel.
      private var _wTransient:Boolean = false;

      // Messzeilen: Zeitleisten-Label der Menue-Wurzel; beim Schliessen alle Kinder auflisten
      private function _wLabelTick() : void
      {
         var i:int = 0;
         var c:DisplayObject = null;
         this._wNudgeTick();
         if(this._h == null || this._h.currentLabel == this._wLbl)
         {
            return;
         }
         this._wLbl = this._h.currentLabel;
         this._wLg("label=" + this._wLbl + " frame=" + this._h.currentFrame + " a=" + this._h.alpha);
         if(this._wWorld)
         {
            return;
         }
         if(this._wLbl == "OpenShort")
         {
            this._wNudge = 10;
         }
         if(this._wQuick != "" && !this._wQuickDone && this._wLbl == "Open")
         {
            this._wQuickSelect();
            return;
         }
         if(this._wQuick != "" && this._wLbl == "CloseShort")
         {
            // Wechsel-Animation ueberspringen (5 Bilder, ~170 ms): Bild 27 meldet onCloseShortAnimComplete
            this._wLg("quick: skipping the switch animation");
            this._h.gotoAndStop(27);
            // das Label sofort melden: der naechste Tick kommt nicht, wenn das Untermenue das Datenmenue schon pausiert hat -
            // dann kam die Meldung erst beim Zurueckkehren und legte das Cover noch einmal ueber das Datenmenue (Video 17-55-15)
            this._wLbl = "CloseShortAnimFast";
            this._wLg("label=CloseShortAnimFast frame=27 a=" + this._h.alpha);
            return;
         }
         if(this._wQuick != "" && this._wLbl == "OpenShort")
         {
            // Schnelltaste: Untermenue zu -> direkt ins Spiel (wie die Schnelltasten des Spiels)
            // Tab im Untermenue = zurueck ins Datenmenue (wie die Schnelltasten des Spiels); ins Spiel geht
            // es mit Tab halten oder derselben Schnelltaste (Bridge)
            this._wLg("quick: back into the data menu");
            while(this._wQuickHidden.length > 0)
            {
               DisplayObject(this._wQuickHidden.pop()).visible = true;
            }
            this._wRestore();
            this._wHolders(true);
            this._wTexVisible(true);
            this._h.visible = true;
            this._wQuick = "";
         }
         if(this._wLbl == "Close")
         {
            // einfach zu, alles auf einmal weg (wie Inventar/Skills): vorher nichts ausblenden.
            // Gemessen 18.10.: der Sprung auf das Endbild blendete Leiste/Fensterschicht bzw. den
            // Inhalt aus, das Menue stand danach noch 1-3 Bilder halb leer da. Darum die Zeitleiste
            // anhalten und "fertig geschlossen" selbst melden (genau was das Endbild tut).
            this._h.dispatchEvent(new Event("SetMenuPaperDollInactive"));
            var hostName:String = getQualifiedClassName(this._h);
            var isMission:Boolean = hostName.indexOf("MissionMenu") >= 0;
            if(hostName.indexOf("DataMenu") >= 0)
            {
               // Datenmenue (Videos 11.12.): hiding the 3D previews in the same frame as the close report came too late - the
               // engine tore the menu down first and drew character + navy 2-3 frames without the frame. Now: this frame hide
               // the previews and clear their backgrounds (the engine reads them while the menu still runs), the next frame close.
               this._h.stop();
               this._wHolders(false);
               this._wTexVisible(false);
               this._wClear();
               this._wCloseDefer = 1;
               this._wLg("close: previews hidden, close report next frame");
               return;
            }
            if(hostName.indexOf("PowersMenu") >= 0)
            {
               this._h.gotoAndPlay(12);
            }
            else
            {
               this._h.stop();
               this._h.dispatchEvent(new Event(isMission ? "TimelineCloseEvent" : "onCloseAnimComplete"));
            }
            if(!isMission)
            {
               // Powers/Datenmenue: die Engine zeigt das Menue noch 2-3 Bilder (Vollbild-Navy bzw.
               // Flaeche ohne Rahmen, gemessen 18.10. 13-55-17) - jetzt sofort alles unsichtbar
               this._wHolders(false);
               this._wClear();
               this._h.visible = false;
            }
            this._wLg("closed at frame " + this._h.currentFrame);
         }
      }

      // 3D-Vorschauen (Spieler, Planet, Waffe, Schiff): die Engine rendert sie unter dem SWF,
      // alpha 0 der Wurzel versteckt sie nicht - darum einzeln aus-/einblenden
      private function _wHolders(param1:Boolean) : void
      {
         var a:Array = [this._h["PlayerPaperDoll_mc"],this._h["PlanetPreview_mc"],this._h["InventoryWeaponPreview_mc"],this._h["ShipPreview_mc"]];
         var i:int = 0;
         while(i < a.length)
         {
            if(a[i] != null)
            {
               a[i].visible = param1;
            }
            i++;
         }
      }

      // beim Schliessen den Szenenhintergrund durchsichtig: die Engine zeigt das Rechteck
      // noch ein paar Bilder, nachdem das Menue weg ist
      private function _wClear() : void
      {
         var n:Array = [["PlayerPaperDoll_mc","PlayerTextureHolder_mc"],["InventoryWeaponPreview_mc","InventoryTextureHolder_mc"],["PlanetPreview_mc","PlanetTextureHolder_mc"]];
         var i:int = 0;
         while(i < n.length)
         {
            try
            {
               Object(this._h[n[i][0]][n[i][1]]).SetBackgroundColor(0);
            }
            catch(e:Error)
            {
               this._wLg("clear failed " + n[i][0] + " " + e.message);
            }
            i++;
         }
         this._wLg("scene backgrounds cleared");
      }

      // Schiff-Schnelltaste: die Bridge versteckt die Textur-Halter selbst (die Engine liest deren eigenes
      // visible); bei der Rueckkehr ins Datenmenue wieder an
      private function _wTexVisible(param1:Boolean) : void
      {
         var n:Array = [["PlayerPaperDoll_mc","PlayerTextureHolder_mc"],["InventoryWeaponPreview_mc","InventoryTextureHolder_mc"],["PlanetPreview_mc","PlanetTextureHolder_mc"]];
         var i:int = 0;
         while(i < n.length)
         {
            try
            {
               this._h[n[i][0]][n[i][1]].visible = param1;
            }
            catch(e:Error)
            {
            }
            i++;
         }
      }

      private function _wRestore() : void
      {
         try
         {
            Object(this._h["PlayerPaperDoll_mc"]["PlayerTextureHolder_mc"]).SetBackgroundColor(198154);
            Object(this._h["InventoryWeaponPreview_mc"]["InventoryTextureHolder_mc"]).SetBackgroundColor(67504895);
            Object(this._h["PlanetPreview_mc"]["PlanetTextureHolder_mc"]).SetBackgroundColor(67504895);
         }
         catch(e:Error)
         {
            this._wLg("restore failed " + e.message);
         }
      }

      // Durchgangs-Datenmenue (Schnelltaste) wird sichtbar, z. B. beim Zurueck aus dem Inventar
      // (Label OpenShort): jetzt erst die Fensterschicht aufbauen, der Deckel geht dabei weg
      private function _wTransientTick(param1:Event) : void
      {
         if(this._h == null)
         {
            return;
         }
         if(this._h.currentLabel == "OpenShort" || this._h.currentLabel == "Open")
         {
            removeEventListener(Event.ENTER_FRAME,this._wTransientTick);
            this._wTransient = false;
            this._wLg("transient data menu is shown now: window layer");
            this._h.visible = true;
            this._wRestore();
            this._wHolders(true);
            this._wInit();
            this._h.addEventListener("onCloseAnimComplete",this._wCloseDone);
            // a quick key can also land here: the engine opens the data menu at CloseShortAnimFast when it thinks it
            // comes back from a sub menu (log 25.10. 10:41:27: F4 showed the empty data menu). Ask for the sub menu now
            // (a pass-through back from a sub menu gets "" - the request was taken already).
            if(this._br.TerminalBridgeQuick != null && getQualifiedClassName(this._h).indexOf("DataMenu") >= 0)
            {
               this._wQuick = String(this._br.TerminalBridgeQuick());
               if(this._wQuick != "")
               {
                  this._wLg("transient data menu with a quick key: " + this._wQuick);
                  this._wQuickHide();
                  if(this._wQuick == "Ship")
                  {
                     this._h.visible = false;
                  }
               }
            }
         }
      }

      private function _wHookFrame(param1:Event) : void
      {
         var p:DisplayObject = this.parent;
         while(p != null && this._br == null)
         {
            try
            {
               if(p["ButtonBar_mc"] != null)
               {
                  this._br = p["ButtonBar_mc"];
                  this._h = p as MovieClip;
               }
            }
            catch(e:Error)
            {
            }
            p = p.parent;
         }
         if(this._h == null)
         {
            return;
         }
         removeEventListener(Event.ENTER_FRAME,this._wHookFrame);
         // schwarzer Deckel, den die Bridge beim Filmstart in das Menue gelegt hat: gehoert jetzt uns (kommt weg, wenn fertig).
         // Umbenannt = die Bridge weiss, dass das Addon da ist (ihre Zeitgrenze entfaellt)
         this._wBlack = this._h.getChildByName("TerminalAddonBlack") as Sprite;
         if(this._wBlack != null)
         {
            this._wBlack.name = "TerminalAddonBlackOwned";
         }
         this._wResearch = getQualifiedClassName(this._h).indexOf("ResearchMenu") >= 0;
         this._wBoard = getQualifiedClassName(this._h).indexOf("MissionBoard") >= 0;
         this._wGenesis = getQualifiedClassName(this._h).indexOf("GenesisTerminal") >= 0;
         this._wWorld = this._wResearch || this._wBoard || this._wGenesis;
         if(this._wGenesis)
         {
            this._wGenHook();
         }
         if(this._wWorld)
         {
            this._h.alpha = 0;
         }
         // 3D-Fenster der Kategorieseite: die Engine zeichnet es trotz alpha 0 (graues Rechteck ueber der Welt,
         // Video 16.11. 13-48-43 bei 1,717 s) - bis zur ersten Kategorieseite maskiert
         this._wModelShow(false);
         if(this._wResearch)
         {
            this._h.addEventListener("CloseMenuAnimComplete",this._wResClose,false,100);
         }
         this._wTransient = !this._wWorld && this._h.currentLabel == "CloseShortAnimFast";
         if(this._wTransient)
         {
            this._wLg("transient data menu (quick entry): no window layer");
            // bis zum Zeigen (OpenShort) unsichtbar: beim Schliessen eines Untermenues ins Spiel
            // stand es sonst 2 Bilder als Vollbild-Navy mit Waffenvorschau da (gemessen 18.10.)
            this._h.visible = false;
            // the 3D scene rectangles (navy background, weapon) are drawn by the engine whether the
            // movie is visible or not: transparent while the menu is only a pass-through
            this._wClear();
            // die Waffenvorschau stand beim Oeffnen des Schiffsmenues (F3) auf dem Navy-Bild (Video 15-51-57)
            this._wHolders(false);
            addEventListener(Event.ENTER_FRAME,this._wTransientTick);
            return;
         }
         this._wLg("host=" + getQualifiedClassName(this._h) + " frame=" + this._h.currentFrame + " lbl=" + this._h.currentLabel + " a=" + this._h.alpha + " fn=" + (this._br.TerminalBridgeBg != null));
         this._wInit();
         if(this._br.TerminalBridgeQuick != null && getQualifiedClassName(this._h).indexOf("DataMenu") >= 0)
         {
            this._wQuick = String(this._br.TerminalBridgeQuick());
            if(this._wQuick != "")
            {
               // Schiff: gar kein Terminal (Vollbild-Menue). Gewaehlt wird beim Label Open (_wLabelTick):
               // frueher (Bild 2) schloss das Spiel das Datenmenue (Log 06:08)
               this._wQuickHide();
               if(this._wQuick == "Ship")
               {
                  this._h.visible = false;
               }
            }
         }
         this._h.addEventListener("onCloseAnimComplete",this._wCloseDone);
      }

      private function _wCloseDone(param1:Event) : void
      {
         this._wLg("onCloseAnimComplete frame=" + this._h.currentFrame);
      }

      public function HailComponent()
      {
         super();
         stop();
         // die Grafiken der Huelle (hailcomponent.swf: INCOMING HAIL ...) nie zeigen; sie entstehen erst nach dem Konstruktor
         this.visible = false;
         this.mouseEnabled = false;
         this.mouseChildren = false;
         addEventListener(Event.ENTER_FRAME,this._wHookFrame);
      }

      internal function frame1() : *
      {
         stop();
      }
      
      internal function frame2() : *
      {
         stop();
      }

   }
}
