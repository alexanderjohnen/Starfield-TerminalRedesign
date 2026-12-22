package
{
   import flash.display.Bitmap;
   import flash.display.BitmapData;
   import flash.display.Graphics;
   import flash.display.Loader;
   import flash.display.MovieClip;
   import flash.display.Sprite;
   import flash.events.Event;
   import flash.events.IOErrorEvent;
   import flash.geom.Matrix;
   import flash.geom.Point;
   import flash.net.URLRequest;

   // ==========================================================================
   // TerminalCover.swf (Terminal-Redesign) - eigene Datei, ueberschreibt nichts.
   // Huelle: Kopie von hailcomponent.swf, deren Zeitleiste genau ein Objekt dieser
   // Klasse ablegt (FFDec legt keine neuen Klassen an). Der Klassenname kommt in
   // HUDMessagesMenu/CursorMenu nicht vor (sonst nimmt Scaleform die Klasse des Traegers). Die Bridge laedt die
   // Datei zur Laufzeit als Kind in HUDMessagesMenu und CursorMenu (beide liegen
   // ueber dem Datenmenue und werden beim Menue-Wechsel nicht ausgeblendet) und
   // ruft TerminalCoverPrepare(Bild) / TerminalCoverShow(an).
   // Gezeichnet wird das Terminal wie im Datenmenue (DataButtonBar): Weltbild-
   // Rand, Rahmen, leerer Bildschirm - in Bildschirmkoordinaten 1920 x 1080,
   // egal wo das Traegermenue seine Wurzel hat (die CursorMenu-Wurzel folgt
   // der Maus).
   // ==========================================================================
   [Embed(source="/_assets/assets.swf", symbol="symbol14")]
   public dynamic class HailComponent extends MovieClip
   {

      public var pointer_mc:MovieClip;

      public var circle_mc:MovieClip;

      public var circle3d_mc:MovieClip;

      public var circlex3d_mc:MovieClip;

      public var cross_mc:MovieClip;

      private static const W_OX:Number = 220;

      private static const W_OY:Number = 92;

      private static const W_DY:Number = 18;

      private static const W_NAVY:uint = 660001;

      private static const W_SCREEN:uint = 727330;

      private static const W_BODY:uint = 7237490;

      private static const W_LIGHT:uint = 11119276;

      private static const W_EDGE:uint = 4868942;

      private static const W_RIM:uint = 10527139;

      private static const W_NOTCH:uint = 5526874;

      private static const W_LBL_D:uint = 3684924;

      private static const W_LED:uint = 6273206;

      private static const W_LED_E:uint = 11920608;

      private static const W_XL:Number = 160;

      private static const W_XR:Number = 1760;

      private static const W_YT:Number = 36;

      private static const W_YB:Number = 1008;

      private static const W_CH:Number = 44;

      private var _tcLayer:Sprite = null;

      private var _tcCover:Sprite = null;

      private var _tcName:String = "";

      private var _tcReady:Boolean = false;

      private var _tcScreen:Sprite = null;

      private var _tcBmp:BitmapData = null;

      private var _tcFullSpr:Sprite = null;

      private var _tcSuppress:Boolean = false;

      private var _tcUsed:Boolean = false;

      private var _tcOnStage:Boolean = false;

      private var _tcWant:Boolean = false;

      // Test 18.10.: zweiter Lader ueber img:// (Bildregister der Engine, evtl. ohne Wartezeit);
      // wer zuerst fertig ist, zeichnet. _tcVia fuer das Log.
      private var _tcLoaderImg:Loader = null;

      private var _tcVia:String = "";

      private var _tcLoader:Loader = null;

      // the live world is around the tablet, darkened by _tcLiveDim (0..1)
      private var _tcLive:Boolean = false;

      private var _tcLiveDim:Number = 0;

      public function HailComponent()
      {
         var i:int = 0;
         super();
         stop();
         // die Zeiger-Grafiken der Huelle nie zeigen
         while(i < this.numChildren)
         {
            this.getChildAt(i).visible = false;
            i++;
         }
         this.mouseEnabled = false;
         this.mouseChildren = false;
         addEventListener(Event.ADDED_TO_STAGE,this._tcHideShell);
         addEventListener(Event.ENTER_FRAME,this._tcFrame);
      }

      // die Grafiken der Huelle (hailcomponent.swf) entstehen erst nach dem Konstruktor:
      // alles ausser unserer Schicht unsichtbar halten - nur unsere Schicht ist sichtbar
      private function _tcHideShell(param1:Event = null) : void
      {
         var i:int = 0;
         while(i < this.numChildren)
         {
            if(this.getChildAt(i) != this._tcLayer && this.getChildAt(i).visible)
            {
               this.getChildAt(i).visible = false;
            }
            i++;
         }
      }

      public function TerminalCoverPrepare(param1:String) : void
      {
         this._tcBuild();
         if(param1 == null)
         {
            param1 = "";
         }
         if(param1 == this._tcName)
         {
            return;
         }
         if(param1.indexOf("live") == 0)
         {
            // "live" or "live:<percent>": no picture to wait for, and it stays that way until the game ends
            this._tcName = param1;
            this._tcLive = true;
            this._tcLiveDim = param1 == "live" ? 0 : Number(param1.substr(5)) / 100;
            this._tcReady = true;
            this._tcDrawCover(null);
            if(this._tcWant)
            {
               this.TerminalCoverShow(true);
            }
            return;
         }
         if(param1 == "")
         {
            // kein Bild dieser Sitzung: nie ein altes stehen lassen, Rand in Rahmenfarbe
            this._tcName = "";
            this._tcLoader = null;
            this._tcLoaderImg = null;
            this._tcReady = false;
            this._tcLayer.visible = false;
            this._tcDrawCover(null);
            return;
         }
         this._tcName = param1;
         this._tcUsed = false;
         this._tcReady = false;
         this._tcVia = "";
         this._tcLoaderImg = new Loader();
         this._tcLoaderImg.contentLoaderInfo.addEventListener(Event.COMPLETE,this._tcLoaded);
         try
         {
            this._tcLoaderImg.load(new URLRequest("img://textures/interface/" + param1));
         }
         catch(e:Error)
         {
         }
         this._tcLoader = new Loader();
         this._tcLoader.contentLoaderInfo.addEventListener(Event.COMPLETE,this._tcLoaded);
         this._tcLoader.contentLoaderInfo.addEventListener(IOErrorEvent.IO_ERROR,this._tcFailed);
         try
         {
            this._tcLoader.load(new URLRequest("../textures/interface/" + param1));
         }
         catch(e:Error)
         {
            this._tcName = "";
         }
      }

      public function TerminalCoverScreen(param1:Object) : void
      {
         var g:Graphics = null;
         var a:Array = String(param1).split(",");
         var m:Matrix = null;
         this._tcBuild();
         g = this._tcScreen.graphics;
         g.clear();
         if(a.length < 3)
         {
            this._wRect(g,W_SCREEN,W_OX,W_OY + W_DY,1480,832);
            return;
         }
         // Kreis ueber die Ecken hinaus: Verhaeltnis 255 = Ecke (Radius 1,41 der Halbachsen)
         m = new Matrix();
         m.createGradientBox(1480 * 1.42,832 * 1.42,0,W_OX + 740 - 1480 * 0.71,W_OY + W_DY + 416 - 832 * 0.71);
         g.beginGradientFill("radial",[parseInt(a[0],16),parseInt(a[1],16),parseInt(a[2],16)],[1,1,1],[0,108,255],m);
         g.drawRect(W_OX,W_OY + W_DY,1480,832);
         g.endFill();
      }

      // Bridge: Schiffsmenue (Vollbild, kein Terminal): nur das Weltbild ueber den ganzen Bildschirm,
      // bis das Menue gezeichnet ist (sonst ~1,7 s Schwarz). Ohne Bild: dunkle Flaeche.
      public function TerminalCoverFull(param1:Boolean) : void
      {
         var m:Matrix = null;
         var g:Graphics = null;
         this._tcBuild();
         if(this._tcFullSpr == null)
         {
            this._tcFullSpr = new Sprite();
            this._tcFullSpr.mouseEnabled = false;
            this._tcLayer.addChild(this._tcFullSpr);
         }
         this._tcFullSpr.visible = param1;
         if(!param1)
         {
            return;
         }
         g = this._tcFullSpr.graphics;
         g.clear();
         if(this._tcBmp != null)
         {
            m = new Matrix();
            m.scale(1920 / this._tcBmp.width,1080 / this._tcBmp.height);
            g.beginBitmapFill(this._tcBmp,m,false,true);
         }
         else
         {
            g.beginFill(0,1);
         }
         g.drawRect(0,0,1920,1080);
         g.endFill();
      }

      // Bridge: Rahmen-Modus - Rahmen und Fotorand bleiben, der Bildschirm ist durchsichtig (ein Menue, das die
      // Bridge in den Terminalbildschirm gesetzt hat, z. B. das Vanilla-Inventar). TerminalCoverShow(false)
      // setzt den Bildschirm zurueck.
      // Bridge: diese Kopie bleibt aus (das CursorMenu folgt der Maus: die Kopie dort zitterte, solange der
      // Rahmen stand - gemessen 19.10.)
      public function TerminalCoverSuppress(param1:Boolean) : void
      {
         this._tcBuild();
         this._tcSuppress = param1;
         if(param1)
         {
            this._tcLayer.visible = false;
         }
      }

      public function TerminalCoverFrame(param1:Boolean) : void
      {
         this._tcBuild();
         this._tcScreen.visible = !param1;
      }

      public function TerminalCoverShow(param1:Boolean) : void
      {
         this._tcBuild();
         this._tcPlace();
         // Test 18.10.: ist das Bild geladen, bleibt die Schicht fast durchsichtig "an", damit sie
         // schon gezeichnet ist (gemessen: das Bild kam sonst immer 4 Bilder nach dem Menue-Start)
         // nach dem ersten Zeigen ganz aus: die fast durchsichtige Schicht lag sonst mit leicht
         // versetzten Kanten ueber dem Menue (Linien am Rand, gemeldet 18.10.)
         this._tcWant = param1;
         if(!param1)
         {
            this._tcScreen.visible = true;
         }
         if(!param1 && this._tcFullSpr != null)
         {
            this._tcFullSpr.visible = false;
         }
         if(param1 && this._tcName != "" && !this._tcReady)
         {
            // Bild noch nicht geladen: nicht mit leerem Navy-Rand zeigen (gemessen 18.10.: die Kopie im
            // CursorMenu war beim Menue-Start noch nicht fertig, die im HUDMessagesMenu schon - und
            // das CursorMenu liegt oben). Wird gezeigt, sobald das Bild da ist.
            this._tcLayer.visible = false;
            return;
         }
         if(param1)
         {
            this._tcUsed = true;
         }
         this._tcLayer.visible = param1 && !this._tcSuppress;
         this._tcLayer.alpha = 1;
      }

      // Bridge: Schicht unter die Wurzel der Buehne legen (CursorMenu): deren Wurzel folgt der Maus und wird vom
      // Eingang nicht im Takt der Platzierung bewegt, das Terminalbild sprang bei Mausbewegung hin und her
      public function TerminalCoverStage(param1:Boolean) : void
      {
         this._tcBuild();
         if(stage == null || this._tcLayer == null || this._tcOnStage)
         {
            return;
         }
         try
         {
            stage.addChildAt(this._tcLayer,0);
            this._tcOnStage = true;
         }
         catch(e:Error)
         {
            this._tcOnStage = false;
         }
      }

      // Schicht auf den ganzen Bildschirm (1920 x 1080) legen, wo auch immer die Wurzel steht
      private function _tcPlace() : void
      {
         var a:Point = null;
         var b:Point = null;
         if(this._tcLayer == null || stage == null)
         {
            return;
         }
         if(this._tcOnStage)
         {
            this._tcLayer.x = 0;
            this._tcLayer.y = 0;
            this._tcLayer.scaleX = stage.stageWidth / 1920;
            this._tcLayer.scaleY = stage.stageHeight / 1080;
            return;
         }
         a = this.globalToLocal(new Point(0,0));
         b = this.globalToLocal(new Point(stage.stageWidth,stage.stageHeight));
         this._tcLayer.x = a.x;
         this._tcLayer.y = a.y;
         this._tcLayer.scaleX = (b.x - a.x) / 1920;
         this._tcLayer.scaleY = (b.y - a.y) / 1080;
      }

      private function _tcFrame(param1:Event) : void
      {
         this._tcHideShell();
         if(this._tcLayer != null && this._tcLayer.visible)
         {
            this._tcPlace();
         }
      }

      private function _tcLoaded(param1:Event) : void
      {
         var viaImg:Boolean = this._tcLoaderImg != null && param1.target == this._tcLoaderImg.contentLoaderInfo;
         var viaFile:Boolean = this._tcLoader != null && param1.target == this._tcLoader.contentLoaderInfo;
         if(!viaImg && !viaFile)
         {
            return;  // ein inzwischen ueberholtes Bild
         }
         if(this._tcReady)
         {
            return;  // der andere Lader war schneller
         }
         this._tcVia = viaImg ? "img" : "file";
         var bm:Bitmap = (viaImg ? this._tcLoaderImg.content : this._tcLoader.content) as Bitmap;
         if(bm != null && bm.bitmapData != null)
         {
            this._tcDrawCover(bm.bitmapData);
            this._tcReady = true;
            // the full screen picture was asked for before this one was loaded (it was drawn as a black area then)
            if(this._tcFullSpr != null && this._tcFullSpr.visible)
            {
               this.TerminalCoverFull(true);
            }
            this._tcPlace();
            if(this._tcWant)
            {
               this._tcUsed = true;
               this._tcLayer.alpha = 1;
               this._tcLayer.visible = !this._tcSuppress;
            }
         }
      }

      private function _tcFailed(param1:Event) : void
      {
         this._tcName = "";
      }


      private function _tcBuild() : void
      {
         var screen:Sprite = null;
         var front:Sprite = null;
         var g:Graphics = null;
         if(this._tcLayer != null)
         {
            return;
         }
         this._tcLayer = new Sprite();
         this._tcLayer.mouseEnabled = false;
         this._tcLayer.mouseChildren = false;
         this._tcLayer.visible = false;
         // leerer Bildschirm (wie das Datenmenue ohne Inhalt)
         screen = new Sprite();
         this._wRect(screen.graphics,W_SCREEN,W_OX,W_OY + W_DY,1480,832);
         this._tcLayer.addChild(screen);
         this._tcScreen = screen;
         // Weltbild-Rand und Rahmen: wie im Datenmenue um W_DY nach unten versetzt
         this._tcCover = new Sprite();
         this._tcCover.y = W_DY;
         this._tcLayer.addChild(this._tcCover);
         this._tcDrawCover(null);
         front = new Sprite();
         front.y = W_DY;
         g = front.graphics;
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
         this._tcLayer.addChild(front);
         addChildAt(this._tcLayer,0);
      }

      private function _tcDrawCover(param1:BitmapData) : void
      {
         var g:Graphics = this._tcCover.graphics;
         var m:Matrix = null;
         var i:int = 0;
         var tri:Array = [[W_XL,W_YT,1,1],[W_XR,W_YT,-1,1],[W_XL,W_YB,1,-1],[W_XR,W_YB,-1,-1]];
         var t:Array = null;
         g.clear();
         this._tcBmp = param1;
         if(this._tcLive)
         {
            if(this._tcLiveDim > 0)
            {
               // in two halves that do not overlap: translucent areas would add up
               this._wPoly(g,0,this._tcLiveDim,[0,- W_DY,1920,- W_DY,1920,540,W_XR,540,W_XR,W_YT + W_CH,W_XR - W_CH,W_YT,W_XL + W_CH,W_YT,W_XL,W_YT + W_CH,W_XL,540,0,540]);
               this._wPoly(g,0,this._tcLiveDim,[0,1080 + W_DY,1920,1080 + W_DY,1920,540,W_XR,540,W_XR,W_YB - W_CH,W_XR - W_CH,W_YB,W_XL + W_CH,W_YB,W_XL,W_YB - W_CH,W_XL,540,0,540]);
            }
            return;
         }
         if(param1 != null)
         {
            m = new Matrix();
            m.scale(1920 / param1.width,1080 / param1.height);
            m.ty = -W_DY;
         }
         while(i < 5)
         {
            if(param1 != null)
            {
               g.beginBitmapFill(param1,m,false,true);
            }
            else
            {
               g.beginFill(W_NAVY,1);
            }
            if(i == 0)
            {
               g.drawRect(0,-W_DY,1920,W_YT + 4 + W_DY);
               g.drawRect(0,W_YB - 4,1920,1080 - W_YB + 4 + W_DY);
            }
            else
            {
               t = tri[i - 1];
               g.moveTo(t[0],t[1]);
               g.lineTo(t[0] + t[2] * W_CH,t[1]);
               g.lineTo(t[0],t[1] + t[3] * W_CH);
               g.lineTo(t[0],t[1]);
            }
            g.endFill();
            i++;
         }
         if(param1 != null)
         {
            g.beginBitmapFill(param1,m,false,true);
         }
         else
         {
            g.beginFill(W_NAVY,1);
         }
         g.drawRect(0,W_YT + 4,W_XL + 4,W_YB - W_YT - 8);
         g.drawRect(W_XR - 4,W_YT + 4,1920 - W_XR + 4,W_YB - W_YT - 8);
         g.endFill();
      }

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
