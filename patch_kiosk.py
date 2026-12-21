"""Patcht die Kiosk-Skripte (genesisterminalkiosk_assetlibrary.swf).

Ausgangspunkt sind reference_kiosk/scripts (unveraenderte Dekompilation);
Ergebnis landet in src/scripts. Jeder Anker muss genau einmal vorkommen -
sonst hat sich die Vorlage geaendert und der Patch muss nachziehen.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REF = ROOT / "reference_kiosk" / "scripts"
OUT = ROOT / "src" / "scripts"
LAYER = ROOT / "src" / "kioskview_layer.as.txt"


class Patch:
    def __init__(self, name: str):
        self.name = name
        text = (REF / name).read_text(encoding="utf-8")
        self.s = re.sub(r"(?m)^[ \t]+$", "", text)

    def rep(self, old: str, new: str) -> None:
        c = self.s.count(old)
        if c != 1:
            sys.exit(f"{self.name}: Anker {c}x gefunden statt 1x:\n{old[:140]}")
        self.s = self.s.replace(old, new)

    def method(self, signature: str, new: str) -> None:
        """Ersetzt eine ganze Methode (ab Signatur bis zur naechsten Methode)."""
        start = self.s.find(signature)
        if start < 0 or self.s.count(signature) != 1:
            sys.exit(f"{self.name}: Methode nicht eindeutig: {signature}")
        nxt = re.compile(r"\n      (?:public|private|internal|override public|override protected|protected) ")
        m = nxt.search(self.s, start + len(signature))
        if m:
            end = m.start() + 1
        else:
            end = self.s.find("\n   }\n}", start) + 1
        self.s = self.s[:start] + new.rstrip("\n") + "\n      \n" + self.s[end:].lstrip("\n")

    def save(self) -> None:
        OUT.mkdir(parents=True, exist_ok=True)
        (OUT / self.name).write_text(self.s, encoding="utf-8")
        print(f"geschrieben: src/scripts/{self.name}")


def kiosk_view() -> None:
    p = Patch("KioskView.as")
    p.rep("   import Shared.AS3.Events.CustomEvent;\n",
          "   import Shared.AS3.Data.BSUIDataManager;\n"
          "   import Shared.AS3.Events.CustomEvent;\n")
    p.rep("   import flash.display.MovieClip;\n",
          "   import flash.display.DisplayObject;\n"
          "   import flash.display.Graphics;\n"
          "   import flash.display.MovieClip;\n"
          "   import flash.display.Shape;\n"
          "   import flash.display.Sprite;\n")
    p.rep("   import flash.events.Event;\n",
          "   import flash.events.Event;\n"
          "   import flash.events.KeyboardEvent;\n"
          "   import flash.geom.ColorTransform;\n"
          "   import flash.geom.Point;\n"
          "   import flash.geom.Rectangle;\n"
          "   import flash.events.MouseEvent;\n"
          "   import flash.ui.Keyboard;\n"
          "   import flash.utils.Timer;\n"
          "   import flash.utils.getTimer;\n")
    p.rep("   import flash.text.TextLineMetrics;\n",
          "   import flash.text.TextFormat;\n"
          "   import flash.text.TextLineMetrics;\n")
    p.rep("      public function KioskView()", LAYER.read_text(encoding="utf-8") + "      public function KioskView()")
    p.rep("this.configParams.VerticalSpacing = 10;", "this.configParams.VerticalSpacing = 3;")
    p.rep('''         addEventListener("onPageRight",this.onPageRight);
      }''', '''         addEventListener("onPageRight",this.onPageRight);
         addEventListener(KeyboardEvent.KEY_DOWN,this._kvKey,true);
         this.PageContents_mc.addEventListener(MouseEvent.MOUSE_WHEEL,this._kvWheel);
         this.ButtonList.addEventListener("kvScroll",this._kvDrawListBar);
         this.ButtonList.addEventListener(ScrollingEvent.SELECTION_CHANGE,this._kvOnSel);
         this.ButtonList.addEventListener(ScrollingEvent.LIST_WOULD_HAVE_SCROLLED,this._kvWouldScroll);
      }''')
    p.method("      public function SetData(param1:Object) : void", '''      public function SetData(param1:Object) : void
      {
         try
         {
            this._kvAwaitT = 0;
            if(this._kvNavData(param1))
            {
               return;
            }
            if(this._kvCrawlData(param1))
            {
               return;
            }
            if(this._kvDbRoute(param1))
            {
               return;
            }
            this._kvSetData(param1);
            this._kvDbAuto(param1);
         }
         catch(e:Error)
         {
            this._kvLog("KV ERR setdata " + e.errorID + ": " + e.message + " " + e.getStackTrace());
            this.Title = "ERR " + e.errorID + ": " + e.message;
         }
      }
      
      private function _kvSetData(param1:Object) : void
      {
         var hasText:Boolean = false;
         var n:int = 0;
         this._kvSplitActs(param1);
         this.KioskData = param1;
         this._kvExpanded = false;
         this._kvTextOpen = true;
         this._kvListOpen = true;
         this._kvPaged = false;
         this._kvPage = 0;
         this._kvScroll = 0;
         this._kvHover = -1;
         this._kvTest = this._kvTestCall;
         this.Title = param1.sHeader;
         n = param1.aIcons.length;
         hasText = param1.sBody != null && param1.sBody != "";
         this._kvMode = this._kvPickMode(param1);
         if(hasText)
         {
            if(n == 0)
            {
               gotoAndStop(this.SHOW_LARGE_BODY_TEXT);
               this.PageContents_mc.gotoAndStop("Long");
            }
            else
            {
               gotoAndStop(this.SHOW_BODY_TEXT);
               this.PageContents_mc.gotoAndStop("Short");
            }
         }
         else
         {
            gotoAndStop(this.HIDE_BODY_TEXT);
         }
         this.KioskButtonListContainer_mc.gotoAndStop(1);
         this.ButtonList.gotoAndStop(1);
         this.ButtonList.SetEntryClass(this.SHORT_ENTRY_CLASS);
         this.ButtonList.FactionName = this.Faction;
         this._kvTextFont = this._kvMode == "A" ? 24 : 22;
         this.ClearBodyText();
         this._kvPrepText();
         if(hasText)
         {
            this.SetBodyText(param1.sBody);
         }
         if(this._kvListMode())
         {
            this._kvGeom();
            this._kvPaged = n > this._kvFit && this._kvMode != "S";
         }
         this._kvRelayout(-1);
      }''')
    p.method("      private function SetBodyText(param1:String) : void", '''      private function SetBodyText(param1:String) : void
      {
         var entry:MovieClip = null;
         var tf:TextField = null;
         var fmt:TextFormat = null;
         var tok:Object = GenesisTerminalShared.GetNextToken(param1.split("\\r").join(" "));
         var idx:uint = 0;
         this._kvTextTotal = 0;
         while(tok.type != GenesisTerminalShared.DT_INVALID)
         {
            entry = null;
            if(tok.type == GenesisTerminalShared.DT_BODY_TEXT)
            {
               entry = new KioskBodyTextEntry(tok,100);
               entry.name = "BodyText" + idx;
               tf = entry.Text_tf as TextField;
               tf.multiline = true;
               tf.wordWrap = true;
               tf.width = this._kvViewW;
               fmt = tf.getTextFormat();
               fmt.size = this._kvTextFont;
               tf.setTextFormat(fmt);
               tf.height = Math.ceil(tf.textHeight) + 8;
            }
            else if(tok.type == GenesisTerminalShared.DT_IMAGE)
            {
               entry = new KioskImageEntry(tok);
               entry.name = "Image" + idx;
            }
            else if(tok.type != GenesisTerminalShared.DT_SUBHEADER)
            {
               throw new Error("Unsupported data entry!");
            }
            if(entry != null)
            {
               entry.x = 0;
               entry.y = this._kvTextTotal;
               this._kvTextTotal += entry.height + 14;
               this.PageContent.addChild(entry);
            }
            idx++;
            tok = GenesisTerminalShared.GetNextToken(tok.resultStr);
         }
         this._kvTextTotal -= 14;
      }''')
    p.method("      public function ProcessUserEvent(param1:String, param2:Boolean) : Boolean", '''      public function ProcessUserEvent(param1:String, param2:Boolean) : Boolean
      {
         var _loc3_:Boolean = false;
         if(param1 == "Accept" && getTimer() - this._kvSwallowT < 600)
         {
            return true;
         }
         if(this._kvDb != null && this._kvDb.typing && (param1 == "Accept" || param1 == "Up" || param1 == "Down" || param1 == "Left" || param1 == "Right"))
         {
            if(param2)
            {
               this._kvTypeEvent(param1);
            }
            return true;
         }
         if(!param2)
         {
            if(param1 == "Accept")
            {
               this.onKioskButtonListEntryPressed();
               _loc3_ = true;
            }
            else if((param1 == "Up" || param1 == "Down") && (this._kvMode == "B" || this._kvMode == "A" && !this._kvListOpen))
            {
               this._kvSetScroll(this._kvScroll + (param1 == "Up" ? -60 : 60));
               _loc3_ = true;
            }
            else if(param1 == "Left")
            {
               _loc3_ = this._kvHorizontal(-1);
            }
            else if(param1 == "Right")
            {
               _loc3_ = this._kvHorizontal(1);
            }
         }
         return _loc3_;
      }''')
    p.rep('''         var _loc1_:Object = this.ButtonList.selectedEntry;
         if(_loc1_ != null)''', '''         var _loc1_:Object = this._kvListOpen ? this.ButtonList.selectedEntry : null;
         if(this._kvExpanded && _loc1_ != null)
         {
            this._kvGoPage(this.ButtonList.selectedIndex);
            return;
         }
         if(_loc1_ != null && _loc1_.kvHome == true && !this._kvTest)
         {
            this._kvGoHome();
            return;
         }
         if(_loc1_ != null && !this._kvTest && this._kvPressOk())''')
    p.save()


def entry() -> None:
    p = Patch("KioskButtonListEntry.as")
    p.rep("   import Shared.AS3.BSContainerEntry;\n",
          "   import Shared.AS3.BSContainerEntry;\n"
          "   import Shared.GlobalFunc;\n")
    p.rep("   import flash.display.MovieClip;\n",
          "   import flash.display.DisplayObject;\n"
          "   import flash.display.Graphics;\n"
          "   import flash.display.MovieClip;\n"
          "   import flash.display.Shape;\n"
          "   import flash.text.TextField;\n"
          "   import flash.text.TextFormat;\n")
    p.rep("      private const DEFAULT_TEXT_SIZE:* = 34;\n", '''      private const DEFAULT_TEXT_SIZE:* = 34;
      
      private static var FactionColors:Object = {"Generic":6846325,"Constellation":3099769,"Ryujin":14950953,"Freestar":9334804,"CrimsonFleet":8985883,"NASA":4750473,"SlaytonAerospace":1923972,"UnitedColonies":6715266,"HouseVaruun":6710886,"ShipUpgrade":1923972,"TerranArmada":8985883,"TrackersAlliance":6846325};
      
      private var _fill:Shape = null;
      
      private var _w:Number = 100;
      
      private var _h:Number = 40;
      
      private var _color:uint = 6846325;
      
      private var _sel:Boolean = false;
      
      private var _locked:Boolean = false;
      
      public static var RowW:Number = 722;
      
      public static var RowH:Number = 75;
      
      public static var RowMode:String = "col";
      
      public static var FontSize:Number = 34;
      
      public static var Centered:Boolean = false;
      
      public static var Pad:Number = 14;

      public static var RailMode:Boolean = false;

      public static var LockPad:Number = 30;

      public static var TextColor:int = -1;

      public static var NoFill:Boolean = false;
      
      public static var GridCols:int = 1;
      
      public static var GridGapX:Number = 0;
      
      public static var GridGapY:Number = 0;
''')
    p.method("      public function set Label(param1:String) : *", '''      public function set Label(param1:String) : *
      {
         var tf:TextField = this.Label_mc.text_tf as TextField;
         var fmt:TextFormat = null;
         tf.autoSize = "none";
         tf.multiline = false;
         tf.wordWrap = false;
         tf.x = Pad;
         tf.width = RowW - Pad * 2 - LockPad;
         GlobalFunc.SetText(tf,param1);
         fmt = tf.getTextFormat();
         fmt.size = FontSize;
         fmt.align = Centered ? "center" : "left";
         if(TextColor >= 0)
         {
            fmt.color = TextColor;
         }
         tf.setTextFormat(fmt);
         if(tf.textWidth > tf.width)
         {
            fmt.size = Math.max(10,FontSize * tf.width / tf.textWidth - 0.5);
            tf.setTextFormat(fmt);
         }
         tf.height = Math.ceil(tf.textHeight) + 6;
         tf.y = Math.round((RowH - tf.height) / 2);
      }''')
    p.method("      override public function SetEntryText(param1:Object) : void", '''      public function SetFaction(param1:String) : void
      {
         var c:* = FactionColors[param1];
         this._color = uint(c != undefined ? c : FactionColors["Generic"]);
         if(this._fill != null)
         {
            this._drawFill();
         }
      }
      
      private function _drawFill() : void
      {
         var gfx:Graphics = this._fill.graphics;
         var k:Number = 0.5;
         var r:uint = 0;
         var gr:uint = 0;
         var b:uint = 0;
         var rad:Number = this._h < 40 ? 4 : 6;
         if(this._locked)
         {
            k = this._sel ? 0.28 : 0.14;
         }
         else if(this._sel)
         {
            k = 1;
         }
         r = ((this._color >> 16) & 255) * k;
         gr = ((this._color >> 8) & 255) * k;
         b = (this._color & 255) * k;
         gfx.clear();
         if(NoFill)
         {
            return;
         }
         gfx.beginFill((r << 16) | (gr << 8) | b,1);
         gfx.drawRoundRect(0,0,this._w,this._h,rad * 2,rad * 2);
         gfx.endFill();
      }
      
      public function ApplyMetrics() : void
      {
         var i:int = 0;
         var c:DisplayObject = null;
         var icon:DisplayObject = null;
         var sc:Number = 1;
         this._w = RowW;
         this._h = RowH;
         Border_mc.x = 0;
         Border_mc.y = 0;
         Border_mc.width = RowW;
         Border_mc.height = RowH;
         while(i < numChildren)
         {
            c = getChildAt(i);
            if(c != Border_mc && c != LockedIcon_mc && c != Label_mc && c != this._fill)
            {
               c.visible = false;
            }
            i++;
         }
         if(this._fill == null)
         {
            this._fill = new Shape();
            addChildAt(this._fill,0);
         }
         Label_mc.x = 0;
         Label_mc.y = 0;
         if(LockedIcon_mc.numChildren > 0)
         {
            LockedIcon_mc.getChildAt(0).visible = false;
         }
         if(LockedIcon_mc.numChildren > 1)
         {
            icon = LockedIcon_mc.getChildAt(1);
            sc = Math.min(1.4,Math.max(0.6,RowH / 50));
            icon.x = RowW - Pad - 10 * sc;
            icon.y = RowH / 2;
            icon.scaleX = sc;
            icon.scaleY = sc;
         }
      }
      
      override public function onRollover() : void
      {
         super.onRollover();
         this._sel = true;
         if(this._fill != null)
         {
            this._drawFill();
         }
      }
      
      override public function onRollout() : void
      {
         super.onRollout();
         this._sel = false;
         if(this._fill != null)
         {
            this._drawFill();
         }
      }
      
      override public function SetEntryText(param1:Object) : void
      {
         this.ApplyMetrics();
         this.Label = param1.sIconName;
         this._locked = param1.bIsLocked == true;
         this.LockedIcon_mc.visible = this._locked && !RailMode;
         this._drawFill();
      }''')
    p.save()


def button_list() -> None:
    p = Patch("KioskButtonList.as")
    p.rep("   import Shared.AS3.BSScrollingContainer;\n",
          "   import Shared.AS3.BSScrollingContainer;\n"
          "   import Shared.AS3.Events.ScrollingEvent;\n"
          "   import flash.events.Event;\n"
          "   import flash.events.KeyboardEvent;\n"
          "   import flash.events.MouseEvent;\n"
          "   import flash.ui.Keyboard;\n")
    p.method("      override protected function UpdateEntryClip(param1:BSContainerEntry, param2:Object) : *", '''      override protected function UpdateEntryClip(param1:BSContainerEntry, param2:Object) : *
      {
         super.UpdateEntryClip(param1,param2);
         (param1 as KioskButtonListEntry).Background_mc.gotoAndStop(this.Faction);
         (param1 as KioskButtonListEntry).SetFaction(this.Faction);
      }

      public function SetSpacing(param1:Number) : void
      {
         this.verticalSpacing = param1;
      }
      
      override protected function PositionEntry(param1:BSContainerEntry, param2:Number) : *
      {
         super.PositionEntry(param1,param2);
         if(KioskButtonListEntry.RowMode == "grid")
         {
            param1.y += Math.floor(param1.clipIndex / KioskButtonListEntry.GridCols) * (KioskButtonListEntry.RowH + KioskButtonListEntry.GridGapY) - param2;
            param1.x += (param1.clipIndex % KioskButtonListEntry.GridCols) * (KioskButtonListEntry.RowW + KioskButtonListEntry.GridGapX);
         }
      }
      
      override protected function UpdateScrollIndicators() : *
      {
         super.UpdateScrollIndicators();
         dispatchEvent(new Event("kvScroll"));
      }
      
      private function _cols() : int
      {
         return KioskButtonListEntry.RowMode == "grid" ? KioskButtonListEntry.GridCols : 1;
      }
      
      override protected function updateScrollPosition(param1:int) : *
      {
         var c:int = this._cols();
         var v:int = param1;
         if(c > 1)
         {
            v = param1 > scrollPosition ? Math.ceil(param1 / c) * c : Math.floor(param1 / c) * c;
            v = Math.max(0,Math.min(maxScrollPosition,v));
         }
         super.updateScrollPosition(v);
      }
      
      override public function onMouseWheel(param1:MouseEvent) : *
      {
         var c:int = this._cols();
         var old:int = scrollPosition;
         if(c <= 1)
         {
            super.onMouseWheel(param1);
            return;
         }
         if(canScroll)
         {
            if(param1.delta != 0)
            {
               scrollPosition = Math.max(0,Math.min(maxScrollPosition,old + (param1.delta > 0 ? -c : c)));
            }
            param1.stopPropagation();
            if(old != scrollPosition)
            {
               selectedIndex += scrollPosition - old;
               dispatchEvent(new ScrollingEvent(ScrollingEvent.PLAY_FOCUS_SOUND,true,true));
            }
         }
      }
      
      override public function onKeyDownHandler(param1:KeyboardEvent) : *
      {
         var c:int = this._cols();
         var t:int = 0;
         if(c <= 1 || disableInput)
         {
            super.onKeyDownHandler(param1);
            return;
         }
         if(param1.keyCode == Keyboard.UP || param1.keyCode == Keyboard.DOWN)
         {
            t = selectedIndex + (param1.keyCode == Keyboard.UP ? -c : c);
            if(t >= 0 && t < entryCount)
            {
               dispatchEvent(new ScrollingEvent(ScrollingEvent.PLAY_FOCUS_SOUND,true,true));
               selectedIndex = t;
            }
            param1.stopPropagation();
         }
      }''')
    p.save()


if __name__ == "__main__":
    kiosk_view()
    entry()
    button_list()
