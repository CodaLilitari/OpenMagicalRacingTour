// OpenMagicalRacingTour setup window for .NET Framework 4.8 on Windows x64.
// All disc I/O and player configuration use the same Python backend as the source build.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;
using System.Web.Script.Serialization;

[assembly: System.Reflection.AssemblyTitle("OpenMagicalRacingTour Setup")]
[assembly: System.Reflection.AssemblyProduct("OpenMagicalRacingTour")]
[assembly: System.Reflection.AssemblyVersion("0.2.0.0")]

namespace Racing {
    internal sealed class Options {
        public int players {get;set;}
        public int scale {get;set;}
        public int msaa {get;set;}
        public bool wide {get;set;}
        public bool fullscreen {get;set;}
        public bool coach {get;set;}
        public bool clear_picture {get;set;}
        public bool hd_movies {get;set;}
        public string sound {get;set;}
        public string textures {get;set;}
        public Options() { players=1; scale=2; textures="dreamcast"; sound="original"; }
    }

    internal sealed class Result {
        public string folder {get;set;}
        public string version {get;set;}
        public bool installed {get;set;}
        public bool extracted {get;set;}
        public Options settings {get;set;}
        public bool restored {get;set;}
        public bool pc_sound {get;set;}
        public bool movie_room {get;set;}
        public Dictionary<string,int> packs {get;set;}
        public string warning {get;set;}
        public string mode {get;set;}
        public string tag {get;set;}
        public string digest {get;set;}
        public long size {get;set;}
        public string path {get;set;}
        public bool ready {get;set;}
    }

    internal sealed partial class Window : Form {
        const int W=Art.W, H=Art.H;
        const string Version="v0.2.0";
        static readonly Color Navy=Art.C(0x071533), Soft=Art.C(0xb9cee8), Sky=Art.C(0x74e8ff);
        static readonly Color Gold=Art.C(0xffd863), White=Art.C(0xf6fbff), Edge=Art.C(0x304c78);
        static readonly Color Mint=Art.C(0x70f7c5), Coral=Art.C(0xffac99);
        static readonly string Root=AppDomain.CurrentDomain.BaseDirectory;
        static readonly string[] Profiles={"dreamcast","detail","full","hd","hd-pc"};
        static readonly int[] Samples={0,2,4,8};
        readonly Bitmap banner=Art.Banner(2);
        string folder=Path.GetFullPath(Path.Combine(Root,"..","MagicalRacing-"+Version));
        string disc="", windows="", notice="";
        bool busy, installed, extracted, error, keyboard, grabbed, inGame, copyCards;
        bool FromTracks() { return !installed && String.Equals(Path.GetFileName(disc),"disc.toc",StringComparison.OrdinalIgnoreCase); }
        string hot="", focused="primary", page="home";
        int progress;
        Point dragAt;
        Options config=new Options();
        Dictionary<string,int> packs=new Dictionary<string,int>();
        readonly List<string> log=new List<string>();
        readonly List<Hotspot> targets=new List<Hotspot>();
        ButtonState ink;

        struct Hotspot {
            public RectangleF bounds;
            public string name;
            public Hotspot(string n,RectangleF b) { name=n;bounds=b; }
        }
        struct ButtonState {
            public Color text, top, bottom, stroke;
            public ButtonState(Color a,Color b,Color c,Color d) {text=a;top=b;bottom=c;stroke=d;}
        }
        public Window() {
            Text="OpenMagicalRacingTour  •  Setup and play";
            AccessibleName=Text;
            AutoScaleMode=AutoScaleMode.None;
            FormBorderStyle=FormBorderStyle.None;
            Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            StartPosition=FormStartPosition.CenterScreen;
            BackColor=Navy;
            MaximizeBox=false;
            KeyPreview=true;
            DoubleBuffered=true;
            AllowDrop=true;
            SetStyle(ControlStyles.ResizeRedraw|ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint,true);
            Rectangle work=Screen.FromPoint(Cursor.Position).WorkingArea;
            float dpi=1;
            using(var g=CreateGraphics()) dpi=g.DpiX/96f;
            float k=Math.Min(Math.Max(1f,dpi),Math.Min((work.Width-30f)/W,(work.Height-24f)/H));
            ClientSize=new Size((int)(W*k),(int)(H*k));
            notice="Choose your Dreamcast image to get started.";
        }
        protected override void OnShown(EventArgs e) {
            base.OnShown(e);
            Run("status",false,"");
        }
        protected override void Dispose(bool disposing) {
            if(disposing) banner.Dispose();
            base.Dispose(disposing);
        }
        void Label(Graphics g,string text,float x,float y,float w,float h,float size,Color c,
                   bool bold=false,int align=0,bool slant=false) {
            FontStyle style=(bold?FontStyle.Bold:FontStyle.Regular)|(slant?FontStyle.Italic:FontStyle.Regular);
            using(var f=new Font("Segoe UI",size,style,GraphicsUnit.Pixel))
            using(var brush=new SolidBrush(c))
            using(var fmt=new StringFormat()) {
                fmt.LineAlignment=StringAlignment.Center;
                fmt.Alignment=align==1?StringAlignment.Center:align==2?StringAlignment.Far:StringAlignment.Near;
                fmt.FormatFlags=StringFormatFlags.NoWrap;
                fmt.Trimming=StringTrimming.EllipsisCharacter;
                g.DrawString(text??"",f,brush,new RectangleF(x,y,w,h),fmt);
            }
        }
        void Area(Graphics g,string key,RectangleF box,bool enabled) {
            if(!enabled)return;
            targets.Add(new Hotspot(key,box));
            if(keyboard && focused==key) {
                box.Inflate(3,3);
                using(var p=Art.Round(box,9))
                using(var pen=new Pen(White,1.7f)){pen.DashStyle=DashStyle.Dot;g.DrawPath(pen,p);}
            }
        }
        void Button(Graphics g,string key,string caption,float x,float y,float w,float h,
                    int type=0,bool enabled=true,RectangleF? hitArea=null) {
            var box=new RectangleF(x,y,w,h);
            bool ok=enabled && (!busy || key=="log" || key=="backlog") && (!inGame || key=="log" || key=="backlog");
            bool over=ok && (hot==key || (keyboard && focused==key));
            if(!ok) ink=new ButtonState(Art.C(0x8498b3),Art.C(0x1a2f4f),Art.C(0x182944),Art.C(0x344667));
            else if(type==1) ink=new ButtonState(Art.C(0x271544),Art.C(over?0xfffaab:0xffe97e),Art.C(over?0xffb737:0xff9b30),Art.C(0xffed99));
            else if(type==2) ink=new ButtonState(Navy,Art.C(over?0xc0ffff:0x81f5ff),Art.C(over?0x63dff5:0x37bdeb),Art.C(0xa1f3ff));
            else ink=new ButtonState(White,Art.C(over?0x365e94:0x253f6a),Art.C(over?0x254275:0x162a50),over?Sky:Art.C(0x48658c));
            if(type==1 && ok)Art.Panel(g,new RectangleF(x,y+3,w,h),10,Art.C(0x993e1b),Art.C(0xc95a1c),Art.C(0xf4802b));
            Art.Panel(g,box,9,ink.top,ink.bottom,ink.stroke);
            if(type==1 && ok) {
                for(int i=0;i<3;i++) {
                    float a=x+w-48+10*i, b=y+h/2;
                    Art.Line(g,Color.FromArgb(80+i*55,Navy),3.7f,a,b-9,a+7,b);
                    Art.Line(g,Color.FromArgb(80+i*55,Navy),3.7f,a+7,b,a,b+9);
                }
            }
            float fs=type==1?23:h>47?18:h>=36?16:14;
            Label(g,caption,x+4,y-1,w-(type==1 && ok?43:8),h,fs,ink.text,true,1,type==1);
            Area(g,key,hitArea??box,ok);
        }
        void WindowControls(Graphics g) {
            foreach (var key in new[] {"min","close"}) {
                int x=key=="min"?879:915;
                var rect=new RectangleF(x,12,30,28);
                var clr=hot==key?Art.C(key=="close"?0xc04e59:0x34679b):Color.FromArgb(205,Navy);
                Art.Panel(g,rect,6,clr,clr,Color.FromArgb(90,White));
                if(key=="min")Art.Line(g,White,2,x+9,28,x+21,28);
                else {
                    Art.Line(g,White,2,x+10,21,x+20,31);
                    Art.Line(g,White,2,x+20,21,x+10,31);
                }
                Area(g,key,rect,true);
            }
        }
        void Disc(Graphics g,float x,float y,Color c,bool check) {
            if(check){
                Art.Dot(g,Color.FromArgb(32,Mint),x,y,23);
                using(var p=new Pen(Mint,2.5f))g.DrawEllipse(p,x-17,y-17,34,34);
                Art.Line(g,Mint,3,x-9,y,x-2,y+7);
                Art.Line(g,Mint,3,x-2,y+7,x+10,y-7);
                return;
            }
            using(var b=new LinearGradientBrush(new RectangleF(x-23,y-23,46,46),White,c,45f))
                g.FillEllipse(b,x-21,y-21,42,42);
            using(var s=new SolidBrush(Color.FromArgb(155,White))){
                g.FillPie(s,x-20,y-20,40,40,208,38);
                g.FillPie(s,x-20,y-20,40,40,28,38);
            }
            Art.Dot(g,Navy,x,y,7);
            Art.Dot(g,c,x,y,5);
            Art.Dot(g,Navy,x,y,3);
            Art.Star(g,White,x+15,y-14,7);
        }
        bool restored, pcSound, legacy;
        bool WindowSound() { return pcSound || windows.EndsWith(".iso",StringComparison.OrdinalIgnoreCase); }
        bool AddingAudio() {return installed && !pcSound && !legacy && WindowSound();}
        bool MissingArt() {return config.textures!="dreamcast" && !packs.ContainsKey(config.textures);}
        bool NeedsPC() { return MissingArt() && config.textures!="hd"; }
        bool IsHD() { return config.textures=="hd" || config.textures=="hd-pc"; }
        void SelectPack(bool enabled) {
            if(legacy)return;
            config.textures=!enabled?"dreamcast":(windows!="" || packs.ContainsKey("hd-pc")?"hd-pc":"hd");
            config.sound=!enabled?"original":restored?"restored":"hd";
            config.clear_picture=enabled;
            config.hd_movies=enabled;
            page="home";focused="primary";Ready();
        }
        string MovieTitle() { return legacy?"New player needed":config.hd_movies?"HD movies":"Original movies"; }
        void PackCard(Graphics g,int y,int step,string title,string note,string key,string option,bool active) {
            Card(g,y,83,active?Art.C(0x387b82):Edge);
            Label(g,step.ToString("00"),50,y+9,58,59,28,active?Sky:Soft,true,1,true);
            Label(g,title,123,y+9,532,31,19,White,true);
            Label(g,note,123,y+37,542,32,15,Soft);
            Button(g,key,option+"   ›",680,y+19,230,44,active?2:0,!legacy);
        }
        void Packs(Graphics g) {
            Heading(g,"HD PACKS","Built locally from your own discs");
            PackCard(g,236,1,"Track and character artwork",config.textures=="hd-pc"?
                "Upscale every texture, including 334 higher-detail PC matches.":config.textures=="detail"?
                "Use larger Windows artwork on its own.":config.textures=="full"?
                "Also use same-size and visually matched Windows artwork.":
                "Build 5,987 double-size textures from the Dreamcast game.","profile",ProfileTitle(),config.textures!="dreamcast");
            PackCard(g,331,2,"Sound and voices",restored?
                "A restored bank is ready. You can still use the original mix.":
                "Play at 48 kHz. A UK ISO can add matching sounds and voices.","packaudio",Setting("sound"),config.sound!="original");
            PackCard(g,426,3,"Movies","Upscale the decoded picture during play. Keep every language.","packfilm",MovieTitle(),config.hd_movies);
            Label(g,legacy?"Keep this player intact and set up a new one for HD packs.":
                "Select HD packs for all three plus Clear picture. Use the arrows above for a custom mix.",30,519,901,29,16,Sky,true);
            Label(g,"Return to the main screen to build or save. Original settings keep installed packs on disk.",30,546,900,28,15,Soft);
            Button(g,"back","Done",30,602,167,54);
            Button(g,"plain","Use originals",213,602,261,54,0,!legacy);
            Button(g,"enhance","Select HD packs",491,601,439,55,1,!legacy);
        }

        bool hasRoom;
        string film="";
        static readonly string[] FilmKeys={"logos","credits","english","french","german","italian","spanish","backup"};
        void Movies(Graphics g) {
            Heading(g,"MOVIE ROOM","8 films    /    Dreamcast    /    4:3");
            Label(g,"Watch from the installed disc. The Movie Room opens in HD and leaves your game settings alone.",
                   30,225,900,30,16,Soft);
            string[] titles={"Opening logos","End credits","English intro","French intro",
                             "German intro","Italian intro","Spanish intro","Disc extra  /  VINTRO.BAK"};
            for(int i=0;i<FilmKeys.Length;++i) {
                int x=30+(i%2)*455,y=269+(i/2)*70;
                var bounds=new RectangleF(x,y,445,59);
                bool active=busy && film==FilmKeys[i];
                Art.Panel(g,bounds,11,Art.C(0x183359),Art.C(0x0c1e3c),active?Gold:Edge);
                Label(g,(i+1).ToString("00"),x+15,y,36,59,18,i==7?Gold:Sky,true,1,true);
                Label(g,titles[i],x+58,y,245,59,17,White,true);
                Button(g,"film-"+FilmKeys[i],active?"Playing":(i==0?"0:57":i==1?"1:47":i==7?"1:36":"1:37")+"   ›",
                       x+323,y+9,108,41,2,true,bounds);
            }
            Label(g,busy || error?notice:"The disc extra is a separate intro in the English folder. It never replaces the game intro.",
                   30,552,901,28,15,error?Gold:Sky,true);
            Label(g,"Space   Pause        Tab   HD or native        M   Mute",30,597,599,28,16,White,true);
            Label(g,"F11   Full screen        Esc   Return to Movie Room",30,625,599,28,15,Soft);
            Button(g,"back","Done",640,600,290,55,1);
        }

        bool updating, autoStarted, staged;
        string updateMode="off", offered="", offeredHash="", updateNote="Check for a newer Windows release when you want.";
        long offerBytes;
        void Updates(Graphics g) {
            Heading(g,"PLAYER UPDATES","Windows x64    /    "+Version);
            Card(g,236,149,Edge);
            Label(g,"When Setup opens",54,249,487,31,19,White,true);
            Label(g,"Off keeps Setup offline. Check asks GitHub for the latest version.",54,278,829,26,15,Soft);
            Button(g,"update-off","Off",54,320,154,43,updateMode=="off"?2:0,!updating);
            Button(g,"update-ask","Check only",222,320,217,43,updateMode=="check"?2:0,!updating);
            Button(g,"update-auto","Download automatically",454,320,307,43,updateMode=="stage"?2:0,!updating);
            Card(g,397,116,staged?Art.C(0x387b82):Edge);
            string title=offered==""?"Current installation":staged?"Ready to open":"New release";
            Label(g,title,54,409,220,31,19,White,true);
            Label(g,offered==""?Version:offered+"   /   "+(offerBytes/1048576.0).ToString("0.0")+" MiB",274,409,457,31,18,staged?Mint:Gold,true);
            Label(g,updateNote,54,441,854,55,15,Sky);
            Label(g,"Automatic downloads are checked and unpacked in a new folder. You choose when to open it.",30,525,900,26,15,Soft);
            Label(g,"Open new Setup can reuse your installed tracks. You decide whether to copy your memory cards.",30,548,900,26,15,Soft);
            Button(g,"back","Done",30,602,168,54);
            Button(g,"checknow",updating?"Working…":"Check now",214,602,258,54,0,!updating);
            Button(g,"getupdate",staged?"Open new Setup":"Get update",490,601,440,55,1,!updating && offered!="");
        }
        void UpdateFinished(string command, Result state, string fault) {
            updating=false;
            if(!String.IsNullOrEmpty(fault) || state==null) {
                updateNote=String.IsNullOrEmpty(fault)?"Could not check the release. Your player is unchanged.":fault;
                Append(updateNote);Invalidate();return;
            }
            updateMode=state.mode;
            offered=state.tag??"";offeredHash=state.digest??"";offerBytes=state.size;staged=state.ready;
            updateNote=command=="update-mode"?(state.mode=="off"?"Automatic checks are off.":state.mode=="check"?
                "Setup will check when it opens. You control downloads.":"Setup will download new releases on launch. It will never run them by itself."):
                staged?"SHA-256 verified. Open the new Setup when you are ready.":
                offered!=""?"Choose Get update to download and verify this release.":
                command=="update-start" && state.mode=="off"?"Automatic checks are off.":"You have the latest release.";
            if(command=="update-open" && staged) {
                try {
                    string expected=Path.GetFullPath(Path.Combine(Root,"..","OpenMagicalRacingTour-Setup-"+offered));
                    if(!Regex.IsMatch(offered,@"^v[0-9]+\.[0-9]+\.[0-9]+$") ||
                       !String.Equals(expected,state.path,StringComparison.OrdinalIgnoreCase))
                        throw new IOException("Unexpected update folder.");
                    string toc=Path.Combine(folder,"tracks","disc.toc");
                    string args=installed && extracted && File.Exists(toc)?"--upgrade \""+toc+"\"":"";
                    using(var process=Process.Start(new ProcessStartInfo(Path.Combine(expected,"Setup.exe"),args) {
                        UseShellExecute=false, WorkingDirectory=expected
                    })) { }
                } catch(Exception ex) {updateNote=ex.Message;}
            }
            Append(updateNote);Invalidate();
        }

        string ProfileTitle() {
            if(config.textures=="hd")return "HD 2×";
            if(config.textures=="hd-pc")return "HD + PC";
            if(config.textures=="detail")return "Best detail";
            if(config.textures=="full")return "Full PC";
            return "Dreamcast";
        }
        string ArtworkHint() {
            if(config.textures=="hd")return "HD 2× builds double-size artwork on your computer using only the Dreamcast disc.";
            if(config.textures=="hd-pc")return "HD + PC doubles the higher-detail matches and the remaining Dreamcast artwork.";
            if(config.textures=="detail")return "Only larger, closely matched artwork. Everything else keeps its Dreamcast look.";
            if(config.textures=="full")return "Use the broader Windows pack, including same-size artwork and visual matches.";
            return "Optional  •  Your UK Windows image can add higher-detail scenery. You can also add it later.";
        }
        string Setting(string key) {
            switch(key) {
                case "scale":return config.scale+"×   •   "+(config.scale*(config.wide?854:640))+" × "+(config.scale*480);
                case "shape":return config.wide?"Widescreen":"Classic 4:3";
                case "msaa":return config.msaa==0?"Off":config.msaa+"× MSAA";
                case "screen":return config.fullscreen?"Fullscreen":"Windowed";
                case "players":return config.players+(config.players==1?" player":" players");
                case "coach":return config.coach?"On":"Off";
                case "picture":return legacy?"New player needed":config.clear_picture?"Clear":"Original";
                case "sound":return legacy?"New player needed":config.sound=="restored"?"Restored  •  48 kHz":
                    config.sound=="hd-dc"?"HD   \u2022   Dreamcast":
                    config.sound=="hd"?(WindowSound()?"HD + PC  •  48 kHz":"HD  •  48 kHz"):"Original  •  44.1 kHz";
            }
            return "";
        }
        string Summary() {
            return config.scale+"×   /   "+Setting("shape")+"   /   "+Setting("screen")+
                "   /   "+Setting("players")+(config.coach?"   /   Coach":"")+(config.msaa>0?"   /   "+Setting("msaa"):"")+
                (config.clear_picture?"   /   Clear":"")+(config.sound=="hd"?"   /   HD audio":config.sound=="hd-dc"?"   /   HD-DC":config.sound=="restored"?"   /   Restored":"");
        }
        void Heading(Graphics g,string title,string right) {
            for(int i=0;i<3;i++) Art.Line(g,Color.FromArgb(98+77*i,Gold),5,30+9*i,219,37+9*i,201);
            Label(g,title,64,189,528,43,23,White,true,0,true);
            Label(g,right,549,191,383,41,14,Soft,false,2);
        }
        void Card(Graphics g,float y,float h,Color rim) {
            Art.Panel(g,new RectangleF(30,y,900,h),13,Art.C(0x162e57),Art.C(0x102344),rim);
        }
        void Home(Graphics g) {
            Heading(g,installed?"READY TO RACE":busy && progress>0?"SETTING UP":"ONE-TIME SETUP",
                "");
            Label(g,Version+"   /   Windows x64",530,190,238,42,14,Soft,false,2);
            Button(g,"updates",staged?"Update ready":offered!=""?"New version":"Updates",788,195,142,32,offered!=""?2:0);
            Card(g,236,79,disc!="" || installed?Art.C(0x307377):Edge);
            Disc(g,74,275,Sky,installed);
            Label(g,installed?"Dreamcast game":"Dreamcast disc",113,245,205,28,19,White,true);
            Label(g,installed?(extracted?"19 TRACKS INSTALLED":"DIRECT READ"):"US   •   V1.001",315,247,365,25,13,installed?Mint:Sky,true);
            Label(g,installed?(extracted?"The original disc image is no longer needed to play.":"Keep your Dreamcast image in its original location."):
                FromTracks()?"Previous player  /  "+Path.GetFileName(Path.GetDirectoryName(Path.GetDirectoryName(disc))):
                disc!=""?Path.GetFileName(disc):"Choose a CHD, GDI or a previous player's tracks\\disc.toc.",113,274,FromTracks()?457:632,28,16,Soft);
            if(installed && hasRoom && !FromTracks())Button(g,"movies","Movie Room",593,254,169,43);
            if(FromTracks())Button(g,"cards",copyCards?"Copy cards   ON":"Copy cards   OFF",593,254,169,43,copyCards?2:0);
            Button(g,installed?"verify":"disc",installed?"Check files":"Browse…",776,254,136,43,installed?0:2);
            Card(g,325,83,config.textures=="dreamcast"?Edge:Art.C(0x79724f));
            bool local=config.textures!="dreamcast" && !MissingArt();
            Disc(g,74,366,Gold,local);
            Label(g,IsHD()?"HD artwork":"Windows disc",113,335,196,28,19,White,true);
            Label(g,local?packs[config.textures].ToString("N0")+" TEXTURES":windows!=""?Path.GetFileName(windows):
                "OPTIONAL   •   UK",310,337,263,26,13,local?Mint:Gold,true);
            Label(g,AddingAudio()?"Save to add matched PC effects and voices.":
                local && IsHD()?(config.textures=="hd"?"Dreamcast HD pack installed.":"HD pack and higher-detail PC artwork installed."):
                config.textures=="hd"?"Built from Dreamcast. The UK disc is optional.":
                config.textures=="hd-pc"?"Upscale the best matches and the Dreamcast artwork.":
                local?(pcSound?"PC art and matching sounds installed.":"Installed. Switch profiles without changing your saves."):
                pcSound && config.textures=="dreamcast"?"Matching PC sounds installed. Switch audio in Settings.":
                config.textures=="dreamcast"?"UK ISO adds detail and audio. LEVEL.PKR adds art only.":
                config.textures=="detail"?"Use only larger, closely matched Windows textures.":
                "Also include same-size images and approximate matches.",113,364,463,29,15,Soft);
            Button(g,"profile",ProfileTitle()+"   ›",593,345,169,43,config.textures=="dreamcast"?0:2);
            Button(g,"windows","Browse…",776,345,136,43,0);
            Card(g,418,70,Edge);
            float a=55,b=444;
            using(var path=new GraphicsPath()){
                path.AddPolygon(new PointF[]{new PointF(a,b+21),new PointF(a,b-5),new PointF(a+15,b-5),
                    new PointF(a+19,b),new PointF(a+36,b),new PointF(a+36,b+21)});
                using(var brush=new SolidBrush(Art.C(0x5199d9)))g.FillPath(brush,path);
            }
            using(var brush=new SolidBrush(Art.C(0x92d5ff)))
                g.FillPolygon(brush,new[]{new PointF(a+5,b+4),new PointF(a+41,b+4),new PointF(a+37,b+21),new PointF(a,b+21)});
            Label(g,installed?"Player folder":"Install folder",113,425,340,25,17,White,true);
            Label(g,folder,113,450,641,26,15,Soft);
            Button(g,"folder",installed?"Switch…":"Change…",776,432,136,42);
            Label(g,Summary(),29,490,722,34,15,Sky,true);
            Button(g,"log","Details",819,494,111,30);
            Status(g);
            bool add=MissingArt() || AddingAudio();
            bool ready=(installed || disc!="") && (!NeedsPC() || windows!="");
            Button(g,"options","Settings",30,602,177,55);
            Button(g,"packs","HD Packs",220,602,161,55,IsHD()?2:0,!legacy);
            Button(g,"save",installed?(AddingAudio()?(MissingArt()?"Add both":"Add sounds"):add?"Add artwork":"Save settings"):"Install only",395,602,199,55,0,ready);
            string action=!installed && disc==""?"Choose disc":!ready?"Choose PC disc":
                installed?(add?"Add & play":"Play"):IsHD()?"Build & play":"Set up & play";
            Button(g,"primary",inGame?"Playing…":busy?"Working…":action,611,601,319,55,1);
        }
        void Status(Graphics g) {
            string message=notice;
            string preview="";
            if(!busy && !error) {
                if(hot=="profile" || (keyboard && focused=="profile"))preview=ArtworkHint();
                else if(hot=="cards" || (keyboard && focused=="cards"))preview="Copy memory cards into the new player. No quick states or settings will be copied.";
                else if(hot=="folder")preview="Select an existing player or a new location for your installation.";
                else if(hot=="verify")preview="Check all track hashes and look for missing artwork.";
                else if(hot=="options")preview="Set picture, sound, local players and the practice display.";
                else if(hot=="packs")preview="Build artwork and sound from your discs and upscale the movies during playback.";
                else if(hot=="movies")preview="Screen the logos, credits, five intros and a disc extra without loading a card.";
                else if(hot=="updates")preview="Manage optional checks and side-by-side downloads.";
                else if(hot=="save" && !installed)preview="Set up the game without launching it.";
                else if(hot=="windows")preview="UK ISO adds art and matching sounds. LEVEL.PKR contains only artwork.";
            }
            if(preview!="")message=preview;
            Color accent=preview!=""?Sky:error?Coral:busy?Gold:installed?Mint:Sky;
            Art.Dot(g,Color.FromArgb(40,accent),39,546,9);
            Art.Dot(g,accent,39,546,4);
            Label(g,message,56,529,877,34,16,accent,true);
            Art.Panel(g,new RectangleF(30,571,900,7),3,Art.C(0x040f29),Art.C(0x152f55),Edge);
            if(progress>0 && !error) Art.Panel(g,new RectangleF(30,571,Math.Max(8,9*progress),7),3,
                busy?Gold:Mint,busy?Art.C(0xff9939):Art.C(0x27aabc),accent);
        }
        void Option(Graphics g,int x,int y,string key,string caption) {
            var box=new RectangleF(x,y,435,70);
            Art.Panel(g,box,12,Art.C(0x162e57),Art.C(0x102344),Edge);
            Label(g,caption,x+10,y+4,415,23,15,Sky,true,1);
            Label(g,Setting(key),x+62,y+25,311,38,20,White,true,1);
            Button(g,key+"-","‹",x+17,y+14,42,42);
            Button(g,key+"+","›",x+376,y+14,42,42);
        }
        void Settings(Graphics g) {
            Heading(g,"RACE SETTINGS","Use the arrows to change a setting.");
            Option(g,30,236,"scale","Render scale");
            Option(g,495,236,"shape","Aspect ratio");
            Option(g,30,314,"msaa","Anti-aliasing");
            Option(g,495,314,"screen","Display");
            Option(g,30,392,"picture","Final picture");
            Option(g,495,392,"sound","Sound");
            Option(g,30,470,"players","Local players");
            Option(g,495,470,"coach","Practice coach   •   solo");
            string which=(hot!=""?hot:focused);
            string hint=legacy?"Use a new player folder to enable the latest picture and sound options.":
                which.StartsWith("sound")?(config.sound=="restored"?"Uses your local restored bank. Music and movies keep the original recordings.":
                    WindowSound()?"HD + PC uses verified PC matches. HD Dreamcast keeps the disc sounds at 48 kHz.":
                    "HD plays at 48 kHz. Add a UK Windows ISO for matched PC sounds."):
                which.StartsWith("coach")?"The solo coach shows lap pace and nearby pickups.":
                which.StartsWith("scale") || which.StartsWith("msaa")?"Higher settings use more graphics memory. Try 2× scale with 4× MSAA first.":
                "Clear smooths jagged edges and sharpens details. Sound can be changed separately.";
            Label(g,hint,30,550,900,30,16,Sky,true);
            Button(g,"packfilm",MovieTitle()+"   ›",30,602,221,54,config.hd_movies?2:0,!legacy);
            Label(g,"Save or play to apply your choices.",261,601,340,55,15,Soft);
            Button(g,"back","Done",611,601,319,55,1);
        }
        int scroll;
        void Details(Graphics g) {
            Heading(g,"SETUP DETAILS","Scroll for earlier messages");
            Card(g,236,333,Edge);
            int n=14;
            scroll=Math.Min(Math.Max(0,log.Count-n),Math.Max(0,scroll));
            int first=Math.Max(0,log.Count-n-scroll);
            for(int i=first;i<Math.Min(first+n,log.Count);i++) {
                Label(g,log[i],48,246+(i-first)*22,865,22,14,i==log.Count-1?(error?Coral:Mint):Soft);
            }
            if(log.Count==0)Label(g,"Local setup is ready. No network access is required.",48,247,858,40,17,White);
            Label(g,"These messages can contain local file paths. Review them before sharing.",30,601,572,55,15,Soft);
            Button(g,"backlog","Back",611,601,319,55,1);
        }
        void Render(Graphics g) {
            targets.Clear();
            Art.Quality(g);
            g.Clear(Navy);
            g.DrawImage(banner,new Rectangle(0,0,W,185));
            if(page=="options")Settings(g);
            else if(page=="packs")Packs(g);
            else if(page=="movies")Movies(g);
            else if(page=="updates")Updates(g);
            else if(page=="log")Details(g);
            else Home(g);
            WindowControls(g);
            using(var p=new Pen(Art.C(0x416596)))g.DrawRectangle(p,0,0,W-1,H-1);
        }
        protected override void OnPaint(PaintEventArgs e) {
            e.Graphics.ScaleTransform(ClientSize.Width/(float)W,ClientSize.Height/(float)H);
            Render(e.Graphics);
        }
        string Hit(Point p) {
            foreach(var t in targets) if(t.bounds.Contains(p.X*(float)W/ClientSize.Width,p.Y*(float)H/ClientSize.Height))return t.name;
            return "";
        }
        string pressed="";
        protected override void OnMouseDown(MouseEventArgs e) {
            base.OnMouseDown(e);
            if(e.Button!=MouseButtons.Left)return;
            keyboard=false;
            pressed=Hit(e.Location);
            if(pressed=="" && e.Y*H/ClientSize.Height<185) {
                grabbed=true;dragAt=e.Location;Capture=true;
            }
            Invalidate();
        }
        protected override void OnMouseUp(MouseEventArgs e) {
            base.OnMouseUp(e);
            if(e.Button!=MouseButtons.Left)return;
            grabbed=false;Capture=false;
            string id=Hit(e.Location);
            if(id!="" && pressed==id) {focused=id;Activate(id);}
            pressed="";
        }
        protected override void OnMouseMove(MouseEventArgs e) {
            base.OnMouseMove(e);
            if(grabbed && e.Button==MouseButtons.Left) {
                Location=new Point(Left+e.X-dragAt.X,Top+e.Y-dragAt.Y);return;
            }
            var id=Hit(e.Location);
            if(id!=hot){hot=id;Cursor=id==""?Cursors.Default:Cursors.Hand;Invalidate();}
        }
        protected override void OnMouseLeave(EventArgs e) {
            base.OnMouseLeave(e);hot="";Invalidate();
        }
        protected override void OnMouseWheel(MouseEventArgs e) {
            base.OnMouseWheel(e);
            if(page=="log"){scroll+=Math.Sign(e.Delta)*4;Invalidate();}
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys code) {
            if(code==Keys.Escape) {
                if(page=="log")Activate("backlog");
                else if(page=="options" || page=="packs" || page=="movies" || page=="updates")Activate("back");
                else Close();
                return true;
            }
            if(page=="log" && (code==Keys.PageUp || code==Keys.PageDown)) {
                scroll+=code==Keys.PageUp?13:-13;Invalidate();return true;
            }
            if(code==(Keys.Control|Keys.V) && page=="home" && !busy && !inGame) {
                try {
                    if(Clipboard.ContainsText()) Pick(Clipboard.GetText().Trim().Trim('"'));
                } catch(Exception ex) { Problem(ex.Message); }
                return true;
            }
            int i=targets.FindIndex(t=>t.name==focused);
            if(code==Keys.Tab || code==(Keys.Tab|Keys.Shift)) {
                keyboard=true; hot="";
                if(targets.Count>0) {
                    i=code==Keys.Tab?(i+1)%targets.Count:(i<=0?targets.Count-1:i-1);
                    focused=targets[i].name;
                    AccessibleDescription=focused;
                }
                Invalidate();return true;
            }
            if((code==Keys.Left || code==Keys.Right) && i>=0 && !busy && !inGame) {
                if(focused=="profile")Cycle(code==Keys.Right?1:-1);
                else if(page=="options" && (focused.EndsWith("-")||focused.EndsWith("+")))
                    Step(focused.Substring(0,focused.Length-1),code==Keys.Right?1:-1);
                else return base.ProcessCmdKey(ref msg,code);
                keyboard=true;hot="";Invalidate();return true;
            }
            if(code==Keys.Enter || code==Keys.Space) {
                if(i>=0)Activate(focused);
                else if(!busy && !inGame && page=="home")Activate(!installed && disc==""?"disc":"windows");
                return true;
            }
            return base.ProcessCmdKey(ref msg,code);
        }
        protected override void OnFormClosing(FormClosingEventArgs e) {
            if(busy && e.CloseReason==CloseReason.UserClosing) {
                e.Cancel=true;notice="Setup is working. Please wait for it to finish before closing.";Invalidate();
            }
            base.OnFormClosing(e);
        }
        protected override void OnDragEnter(DragEventArgs e) {
            e.Effect=!busy && !inGame && page=="home" && e.Data.GetDataPresent(DataFormats.FileDrop)?
                DragDropEffects.Copy:DragDropEffects.None;
        }
        protected override void OnDragDrop(DragEventArgs e) {
            if(busy || inGame || page!="home")return;
            string[] files=e.Data.GetData(DataFormats.FileDrop) as string[];
            if(files==null || files.Length==0)return;
            try{
                if(files.Length>2 || (files.Length==2 && (installed || Kind(files[0])+Kind(files[1])!=3))) {
                    Problem("Drop one Dreamcast disc and, optionally, one Windows image.");return;
                }
                foreach(var f in files)if(!Pick(f))break;
            } catch(Exception ex) { Problem(ex.Message); }
        }
        static int Kind(string path) {
            switch(Path.GetExtension(path).ToLowerInvariant()) {
                case ".chd":case ".gdi":return 1;
                case ".toc":return String.Equals(Path.GetFileName(path),"disc.toc",StringComparison.OrdinalIgnoreCase)?1:0;
                case ".iso":case ".pkr":return 2;
                default:return 0;
            }
        }
        bool Pick(string f) {
            if(!Path.IsPathRooted(f) || !File.Exists(f)){Problem("Choose a local file with a full path.");return false;}
            if(Kind(f)==2) {
                windows=f;
                if(config.textures=="hd")config.textures="hd-pc";
                else if(!MissingArt() && !(AddingAudio() && packs.Count>0))config.textures=packs.ContainsKey("detail") && !packs.ContainsKey("full")?"full":"detail";
            } else if(Kind(f)==1 && !installed){disc=f;copyCards=false;}
            else if(Kind(f)==1) {Problem("To use a different disc, first select a new player folder.");return false;}
            else {Problem("Choose a Dreamcast CHD or GDI, UK Windows ISO or LEVEL.PKR.");return false;}
            Ready();return true;
        }
        void Ready() {
            error=false;
            if(!installed && disc=="")notice="Choose your Dreamcast image to get started.";
            else if(NeedsPC() && windows=="")notice="Choose your UK Windows disc, or switch the artwork back to Dreamcast.";
            else if(FromTracks())notice=copyCards?"Close the previous player first. Its memory cards will be copied to the new player.":
                "Reuse all 19 tracks. Your previous player and saves will stay where they are.";
            else if(!installed)notice=IsHD()?"Ready to build HD packs. Allow several minutes and 4 GiB of free space.":
                "Ready to install. Allow several minutes and at least 3 GiB of free space.";
            else if(AddingAudio())notice="Add matching Windows sounds now. Choose your sound in Settings.";
            else if(MissingArt())notice="New artwork will be added alongside your current files.";
            else notice="Your player is ready. Use Settings to change how you race.";
            progress=installed?100:0;
            Invalidate();
        }
        void Choose(bool pc) {
            using(var d=new OpenFileDialog()) {
                d.Title=pc?"Select your UK Windows image or LEVEL.PKR":"Select your Dreamcast US V1.001 disc";
                d.Filter=pc?"UK Windows disc or archive (*.iso, *.pkr)|*.iso;*.pkr":
                    "Dreamcast disc or installed tracks (*.chd, *.gdi, disc.toc)|*.chd;*.gdi;disc.toc";
                d.RestoreDirectory=true;
                if(d.ShowDialog(this)==DialogResult.OK)Pick(d.FileName);
            }
        }
        void Folder() {
            using(var d=new FolderBrowserDialog()) {
                d.Description="Choose a player folder, an empty folder, or a parent directory for a new MagicalRacing-"+Version+" folder.";
                if(Directory.Exists(folder))d.SelectedPath=folder;
                else if(Directory.Exists(Path.GetDirectoryName(folder)))d.SelectedPath=Path.GetDirectoryName(folder);
                if(d.ShowDialog(this)!=DialogResult.OK)return;
                string dest=d.SelectedPath;
                if(!File.Exists(Path.Combine(dest,"omrt-player.json")) && System.Linq.Enumerable.Any(Directory.EnumerateFileSystemEntries(dest)))
                    dest=Path.Combine(dest,"MagicalRacing-"+Version);
                Run("status",false,dest);
            }
        }
        void Cycle(int n) {
            int count=legacy?3:Profiles.Length;
            config.textures=Profiles[(Array.IndexOf(Profiles,config.textures)+n+count)%count];
            Ready();
        }
        void Step(string k,int n) {
            switch(k) {
                case "scale":config.scale=(config.scale-1+n+8)%8+1;break;
                case "shape":config.wide=!config.wide;break;
                case "msaa":config.msaa=Samples[(Array.IndexOf(Samples,config.msaa)+n+4)%4];break;
                case "screen":config.fullscreen=!config.fullscreen;break;
                case "players":config.players=(config.players-1+n+4)%4+1;break;
                case "coach":config.coach=!config.coach;break;
                case "picture":if(!legacy)config.clear_picture=!config.clear_picture;break;
                case "sound":
                    if(legacy)break;
                    var modes=new List<string>{"original","hd"};
                    if(WindowSound() || config.sound=="hd-dc")modes.Add("hd-dc");
                    if(restored)modes.Add("restored");
                    config.sound=modes[(modes.IndexOf(config.sound)+n+modes.Count)%modes.Count];
                    break;
            }
            Invalidate();
        }
        void Activate(string key) {
            hot="";
            try {
                if(key=="close"){Close();return;}
                if(key=="min"){WindowState=FormWindowState.Minimized;return;}
                if(key=="log"){page="log";scroll=0;focused="backlog";Invalidate();return;}
                if(key=="backlog"){page="home";focused="primary";Invalidate();return;}
                if(inGame || busy)return;
                if(key.StartsWith("film-",StringComparison.Ordinal) && page=="movies" && installed && hasRoom) {
                    film=key.Substring(5);
                    if(Array.IndexOf(FilmKeys,film)>=0)Run("movie",false,folder);
                    return;
                }
                switch(key) {
                    case "movies":if(installed && hasRoom){page="movies";focused="film-logos";Ready();}break;
                    case "disc":Choose(false);break;
                    case "cards":if(FromTracks()){copyCards=!copyCards;Ready();}break;
                    case "windows":Choose(true);break;
                    case "folder":Folder();break;
                    case "profile":Cycle(1);break;
                    case "options":page="options";focused="scale+";break;
                    case "packs":if(!legacy){page="packs";focused="enhance";}break;
                    case "plain":SelectPack(false);break;
                    case "enhance":SelectPack(true);break;
                    case "packfilm":if(!legacy)config.hd_movies=!config.hd_movies;break;
                    case "packaudio":Step("sound",1);break;
                    case "updates":page="updates";focused="checknow";break;
                    case "update-off":Run("update-mode",false,"off");break;
                    case "update-ask":Run("update-mode",false,"check");break;
                    case "update-auto":Run("update-mode",false,"stage");break;
                    case "checknow":Run("update-check",false,"");break;
                    case "getupdate":if(offered!="")Run(staged?"update-open":"update-stage",false,"");break;
                    case "back":page="home";focused="primary";Ready();break;
                    case "verify":Run("verify",false,folder);break;
                    case "primary":case "save":
                        if(!installed && disc=="")Choose(false);
                        else if(NeedsPC() && windows=="")Choose(true);
                        else Run(installed?"save":"create",key=="primary",folder);
                        break;
                    default:
                        if(page=="options" && (key.EndsWith("-") || key.EndsWith("+")))
                            Step(key.Substring(0,key.Length-1),key.EndsWith("+")?1:-1);
                        break;
                }
            } catch(Exception ex) { Problem(ex.Message); }
            Invalidate();
        }
        void Append(string line) {
            if(String.IsNullOrWhiteSpace(line))return;
            log.Add(line.Trim());
            if(log.Count>1500)log.RemoveRange(0,120);
        }
        void Problem(string why) {
            error=true;progress=0;
            notice=String.IsNullOrEmpty(why)?"Setup could not finish. Open Details for more information.":why;
            foreach(string s in notice.Split('\n'))Append(s);
            notice=notice.Replace('\r',' ').Replace('\n',' ');
            Invalidate();
        }
        void Post(Action a) {
            try {if(IsHandleCreated && !IsDisposed)BeginInvoke(a);}
            catch(InvalidOperationException) { }
        }
        int matched;
        void Report(string line) {
            Append(line);
            int next=0;
            var t=Regex.Match(line,@"^track (\d+): (\d+)/(\d+)");
            var p=Regex.Match(line,@"^\s*(root|small)\s+(\w+)\s*: paired");
            if(t.Success) {
                int track=int.Parse(t.Groups[1].Value);
                int done=int.Parse(t.Groups[2].Value), count=Math.Max(1,int.Parse(t.Groups[3].Value));
                int order=track==1?0:track==3?1:track==19?2:track==2?3:track;
                next=5+Math.Min(44,(int)((order+(double)done/count)*45/19));
                notice="Extracting "+(order<3?"data":"audio")+" track "+track+"   •   "+(done*100/count)+"% of this track";
            } else if(p.Success) {
                matched=Math.Min(36,matched+1);
                int start=installed?10:76;
                next=start+matched*((IsHD()?85:98)-start)/36;
                notice="Matching Windows artwork   •   "+matched+" of 36   /   "+p.Groups[2].Value;
            } else if(line.StartsWith("HD artwork ")) {
                var hd=Regex.Match(line,@"^HD artwork (\d+)/36");
                if(hd.Success) {
                    int done=int.Parse(hd.Groups[1].Value);
                    int start=config.textures=="hd-pc"?85:installed?9:74;
                    next=start+done*(98-start)/36;
                    notice="Building HD artwork   •   "+done+" of 36";
                }
            } else if(page=="movies" && line.StartsWith("Playing ")) {notice=line;}
            else if(line.StartsWith("Checking installed")) {next=6;notice="Checking installed Dreamcast data…";}
            else if(line.StartsWith("Checking all")) {next=25;notice="Verifying 19 Dreamcast tracks and installed artwork…";}
            else if(line.StartsWith("Checking your Windows")) {next=2;notice="Checking your Windows disc…";}
            else if(line.StartsWith("Checking disc")) {next=4;notice="Checking your Dreamcast disc…";}
            else if(line.StartsWith("Build directory")) {next=51;notice="Preparing native code from your disc…";}
            else if(line.StartsWith("Compiling")) {next=config.textures=="dreamcast"?73:62;notice="Building your player. This can take a few minutes…";}
            else if(line.StartsWith("Building optional")) {next=76;notice="Comparing Dreamcast and Windows artwork…";}
            else if(line.StartsWith("Preparing the local sound")) {next=IsHD()?69:98;notice="Matching effects and voice recordings…";}
            else if(line.StartsWith("Packaged player")) {next=IsHD()?73:99;notice=IsHD()?"Preparing artwork…":"Saving your settings…";}
            progress=Math.Max(next,progress);
            Invalidate();
        }
        void Run(string command,bool play,string dest) {
            if(busy || inGame)return;
            bool update=command.StartsWith("update-",StringComparison.Ordinal);
            if(update) {
                if(updating)return;
                updating=true;
                updateNote=command=="update-mode"?"Saving your preference…":command=="update-stage"?
                    "Downloading and verifying the new Setup…":command=="update-open"?
                    "Checking the staged files…":"Checking for a published release…";
            } else {
                busy=true;error=false;matched=0;progress=command=="status"?0:1;
                notice=command=="status"?"Looking for your player…":command=="verify"?"Checking files…":
                    command=="movie"?"Checking the original movie track…":
                    command=="create"?"Opening included tools…":"Applying settings…";
                Append(notice);
            }
            Invalidate();
            string input=new JavaScriptSerializer().Serialize(new {
                action=command,folder=dest,disc=disc,windows=windows,settings=config,
                copy_cards=copyCards && FromTracks(), film=film,
                mode=update?dest:"",tag=offered,digest=offeredHash
            });
            ThreadPool.QueueUserWorkItem(delegate {
                Result state=null;
                string fault="";
                try {
                    string python=Path.Combine(Root,"python","python.exe");
                    if(!File.Exists(python) || !File.Exists(Path.Combine(Root,"tools","desktop.py")))
                        throw new IOException("Extract the entire Windows Full ZIP to a writable folder, then reopen Setup.");
                    var start=new ProcessStartInfo(python,@"-B -u -X utf8 tools\desktop.py") {
                        WorkingDirectory=Root, UseShellExecute=false, CreateNoWindow=true, RedirectStandardInput=true,
                        RedirectStandardOutput=true, RedirectStandardError=true, StandardOutputEncoding=Encoding.UTF8,
                        StandardErrorEncoding=Encoding.UTF8
                    };
                    start.EnvironmentVariables["PYTHONDONTWRITEBYTECODE"]="1";
                    start.EnvironmentVariables["TEMP"]=start.EnvironmentVariables["TMP"]=start.EnvironmentVariables["TMPDIR"]=Root;
                    var json=new JavaScriptSerializer();
                    using(var worker=new Process {StartInfo=start}) {
                        worker.ErrorDataReceived+=(s,e)=>{if(e.Data!=null) Post(()=>Report(e.Data));};
                        worker.Start();
                        worker.BeginErrorReadLine();
                        byte[] bytes=Encoding.UTF8.GetBytes(input+"\n");
                        worker.StandardInput.BaseStream.Write(bytes,0,bytes.Length);
                        worker.StandardInput.Close();
                        string line;
                        while((line=worker.StandardOutput.ReadLine())!=null) {
                            if(line.StartsWith("OMRT_RESULT "))state=json.Deserialize<Result>(line.Substring(12));
                            else if(line.StartsWith("OMRT_ERROR "))fault=json.Deserialize<string>(line.Substring(11));
                            else {string row=line;Post(()=>Report(row));}
                        }
                        worker.WaitForExit();
                        if(worker.ExitCode!=0 && fault=="")fault="Setup exited with code "+worker.ExitCode+". See Details.";
                    }
                } catch(Exception ex) { fault=ex.Message; }
                if(update)Post(()=>UpdateFinished(command,state,fault));
                else Post(()=>Finished(command,state,fault,play));
            });
        }
        void Finished(string command,Result state,string fault,bool play) {
            busy=false;
            if(!String.IsNullOrEmpty(fault) || state==null || state.settings==null || state.packs==null ||
               (command!="status" && !state.installed)) {
                Problem(fault);return;
            }
            if(command=="movie") {Ready();return;}
            hasRoom=state.movie_room;
            bool changed=installed && !state.installed;
            folder=state.folder;installed=state.installed;extracted=state.extracted;
            packs=state.packs;
            restored=state.restored;pcSound=state.pc_sound;legacy=installed && state.version=="v0.1.0";
            if(command!="verify" && (installed || changed))config=state.settings;
            if(installed && command!="verify"){disc="";windows="";}
            if(changed)windows="";
            Ready();
            if(command=="create")notice="Setup complete. Your player is ready.";
            if(command=="save")notice="Settings saved. Your player is ready.";
            if(command=="verify")notice=extracted?"All 19 track hashes match. Player, sound and art files checked.":"Player files and direct disc path checked.";
            if(!String.IsNullOrEmpty(state.warning))notice=state.warning;
            Append(notice);
            if(page=="home")focused=installed?"primary":disc==""?"disc":"primary";
            if(installed && play)StartPlayer();
            if(command=="status" && !autoStarted) {
                autoStarted=true;
                string[] args=Environment.GetCommandLineArgs();
                if(!installed && args.Length==3 && args[1]=="--upgrade" &&
                   String.Equals(Path.GetFileName(args[2]),"disc.toc",StringComparison.OrdinalIgnoreCase) &&
                   Path.IsPathRooted(args[2]) && File.Exists(args[2]))Pick(args[2]);
                if(File.Exists(Path.Combine(Root,"omrt-updates.json")))Run("update-start",false,"");
            }
            Invalidate();
        }
        ProcessStartInfo PlayerStart() {
            var start=new ProcessStartInfo(Path.Combine(folder,"OpenMagicalRacingTour.exe")) {
                WorkingDirectory=folder, UseShellExecute=false, CreateNoWindow=true
            };
            foreach(string key in new[]{"KR_SHOT","KR_SHOT_HIDDEN","KR_PLAY_NO_BOXES","KR_TEST","KR_DISC"})
                start.EnvironmentVariables.Remove(key);
            start.EnvironmentVariables["OMRT_COACH"]=config.coach?"1":"0";
            return start;
        }
        void StartPlayer() {
            try {
                var player=Process.Start(PlayerStart());
                inGame=true;notice="Race in progress. Close the player to return to Setup.";
                WindowState=FormWindowState.Minimized;
                ThreadPool.QueueUserWorkItem(delegate {
                    try {
                        using(player) {
                            player.WaitForExit();
                            int code=player.ExitCode;
                            Post(()=>Returned(code==0?"":"The player exited with code "+code+"."));
                        }
                    } catch(Exception ex) { Post(()=>Returned(ex.Message)); }
                });
            } catch(Exception ex) { Problem(ex.Message); }
        }
        void Returned(string problem) {
            inGame=false;WindowState=FormWindowState.Normal;
            if(problem!="")Problem(problem);else Ready();
        }
    }
    static class Program {
        [STAThread]
        static void Main() {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new Window());
        }
    }
}
