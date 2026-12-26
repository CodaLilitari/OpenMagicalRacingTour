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
[assembly: System.Reflection.AssemblyVersion("0.1.0.0")]

namespace Racing {
    internal sealed class Options {
        public int players {get;set;}
        public int scale {get;set;}
        public int msaa {get;set;}
        public bool wide {get;set;}
        public bool fullscreen {get;set;}
        public bool coach {get;set;}
        public string textures {get;set;}
        public Options() { players=1; scale=2; textures="dreamcast"; }
    }

    internal sealed class Result {
        public string folder {get;set;}
        public string version {get;set;}
        public bool installed {get;set;}
        public bool extracted {get;set;}
        public Options settings {get;set;}
        public Dictionary<string,int> packs {get;set;}
        public string warning {get;set;}
    }

    internal sealed partial class Window : Form {
        const int W=Art.W, H=Art.H;
        const string Version="v0.1.0";
        static readonly Color Navy=Art.C(0x071533), Soft=Art.C(0xb9cee8), Sky=Art.C(0x74e8ff);
        static readonly Color Gold=Art.C(0xffd863), White=Art.C(0xf6fbff), Edge=Art.C(0x304c78);
        static readonly Color Mint=Art.C(0x70f7c5), Coral=Art.C(0xffac99);
        static readonly string Root=AppDomain.CurrentDomain.BaseDirectory;
        static readonly string[] Profiles={"dreamcast","detail","full"};
        static readonly int[] Samples={0,2,4,8};
        readonly Bitmap banner=Art.Banner(2);
        string folder=Path.GetFullPath(Path.Combine(Root,"..","MagicalRacing-"+Version));
        string disc="", windows="", notice="";
        bool busy, installed, extracted, error, keyboard, grabbed, inGame;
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
                    int type=0,bool enabled=true) {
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
            Area(g,key,box,ok);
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
        bool MissingArt() {return config.textures!="dreamcast" && !packs.ContainsKey(config.textures);}
        string ProfileTitle() {
            if(config.textures=="detail")return "Best detail";
            if(config.textures=="full")return "Full PC";
            return "Dreamcast";
        }
        string ArtworkHint() {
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
            }
            return "";
        }
        string Summary() {
            return config.scale+"×   /   "+Setting("shape")+"   /   "+Setting("screen")+
                "   /   "+Setting("players")+(config.coach?"   /   Coach":"")+(config.msaa>0?"   /   "+Setting("msaa"):"");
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
                "OpenMagicalRacingTour    /    "+Version+"    /    Windows x64");
            Card(g,236,79,disc!="" || installed?Art.C(0x307377):Edge);
            Disc(g,74,275,Sky,installed);
            Label(g,installed?"Dreamcast game":"Dreamcast disc",113,245,205,28,19,White,true);
            Label(g,installed?(extracted?"19 TRACKS INSTALLED":"DIRECT READ"):"US   •   V1.001",315,247,365,25,13,installed?Mint:Sky,true);
            Label(g,installed?(extracted?"The original disc image is no longer needed to play.":"Keep your Dreamcast image in its original location."):
                disc!=""?Path.GetFileName(disc):"Drop your CHD or GDI here, or choose a file.",113,274,632,28,16,Soft);
            Button(g,installed?"verify":"disc",installed?"Check files":"Browse…",776,254,136,43,installed?0:2);
            Card(g,325,83,config.textures=="dreamcast"?Edge:Art.C(0x79724f));
            bool local=config.textures!="dreamcast" && !MissingArt();
            Disc(g,74,366,Gold,local);
            Label(g,"Windows artwork",113,335,196,28,19,White,true);
            Label(g,local?packs[config.textures].ToString("N0")+" TEXTURES":windows!=""?Path.GetFileName(windows):
                "OPTIONAL   •   UK",310,337,263,26,13,local?Mint:Gold,true);
            Label(g,local?"Installed. Switch profiles anytime without changing your saves.":
                config.textures=="dreamcast"?"Drop a UK ISO or LEVEL.PKR for higher-detail scenery.":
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
            bool add=MissingArt();
            bool ready=(installed || disc!="") && (!add || windows!="");
            Button(g,"options","Settings",30,602,177,55);
            Button(g,"save",installed?(add?"Add artwork":"Save settings"):"Install only",395,602,199,55,0,ready);
            string action=!installed && disc==""?"Choose disc":!ready?"Choose PC disc":
                installed?(add?"Add & play":"Play"):"Set up & play";
            Button(g,"primary",inGame?"Playing…":busy?"Working…":action,611,601,319,55,1);
        }
        void Status(Graphics g) {
            string message=notice;
            string preview="";
            if(!busy && !error) {
                if(hot=="profile" || (keyboard && focused=="profile"))preview=ArtworkHint();
                else if(hot=="folder")preview="Select an existing player or a new location for your installation.";
                else if(hot=="verify")preview="Check all track hashes and look for missing artwork.";
                else if(hot=="options")preview="Choose the screen size, players and practice display.";
                else if(hot=="save" && !installed)preview="Set up the game without launching it.";
                else if(hot=="windows")preview="Use your own UK Windows disc image or its original LEVEL.PKR.";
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
            var box=new RectangleF(x,y,435,84);
            Art.Panel(g,box,12,Art.C(0x162e57),Art.C(0x102344),Edge);
            Label(g,caption,x+10,y+5,415,25,15,Sky,true,1);
            Label(g,Setting(key),x+62,y+27,311,44,20,White,true,1);
            Button(g,key+"-","‹",x+17,y+23,42,41);
            Button(g,key+"+","›",x+376,y+23,42,41);
        }
        void Settings(Graphics g) {
            Heading(g,"RACE SETTINGS","Use the arrows to change a setting.");
            Option(g,30,236,"scale","Render scale");
            Option(g,495,236,"shape","Aspect ratio");
            Option(g,30,330,"msaa","Anti-aliasing");
            Option(g,495,330,"screen","Display");
            Option(g,30,424,"players","Local players");
            Option(g,495,424,"coach","Practice coach   •   solo");
            Label(g,"High scales and MSAA need more graphics memory. The coach shows lap pace and nearby pickups.",
                29,516,910,27,15,Soft);
            Label(g,"Enter   Start       Arrows   Steer       Space   Gas       Left Shift   Brake       E   Hop",
                29,548,909,31,16,Sky,true);
            Label(g,"Your choices are saved when you install, save or play.",29,601,534,55,16,Soft);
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
                else if(page=="options")Activate("back");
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
                case ".iso":case ".pkr":return 2;
                default:return 0;
            }
        }
        bool Pick(string f) {
            if(!Path.IsPathRooted(f) || !File.Exists(f)){Problem("Choose a local file with a full path.");return false;}
            if(Kind(f)==2) {
                windows=f;
                if(!MissingArt())config.textures=packs.ContainsKey("detail") && !packs.ContainsKey("full")?"full":"detail";
            } else if(Kind(f)==1 && !installed)disc=f;
            else if(Kind(f)==1) {Problem("To use a different disc, first select a new player folder.");return false;}
            else {Problem("Choose a Dreamcast CHD or GDI, UK Windows ISO or LEVEL.PKR.");return false;}
            Ready();return true;
        }
        void Ready() {
            error=false;
            if(!installed && disc=="")notice="Choose your Dreamcast image to get started.";
            else if(MissingArt() && windows=="")notice="Choose your UK Windows disc, or switch the artwork back to Dreamcast.";
            else if(!installed)notice="Ready to install. Allow several minutes and at least 3 GiB of free space.";
            else if(MissingArt())notice="New artwork will be added alongside your current files.";
            else notice="Your player is ready. Use Settings to change how you race.";
            progress=installed?100:0;
            Invalidate();
        }
        void Choose(bool pc) {
            using(var d=new OpenFileDialog()) {
                d.Title=pc?"Select your UK Windows image or LEVEL.PKR":"Select your Dreamcast US V1.001 disc";
                d.Filter=pc?"UK Windows disc or archive (*.iso, *.pkr)|*.iso;*.pkr":
                    "Dreamcast disc (*.chd, *.gdi)|*.chd;*.gdi";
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
            config.textures=Profiles[(Array.IndexOf(Profiles,config.textures)+n+3)%3];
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
                switch(key) {
                    case "disc":Choose(false);break;
                    case "windows":Choose(true);break;
                    case "folder":Folder();break;
                    case "profile":Cycle(1);break;
                    case "options":page="options";focused="scale+";break;
                    case "back":page="home";focused="primary";Ready();break;
                    case "verify":Run("verify",false,folder);break;
                    case "primary":case "save":
                        if(!installed && disc=="")Choose(false);
                        else if(MissingArt() && windows=="")Choose(true);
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
                next=start+matched*(98-start)/36;
                notice="Matching Windows artwork   •   "+matched+" of 36   /   "+p.Groups[2].Value;
            } else if(line.StartsWith("Checking installed")) {next=6;notice="Checking installed Dreamcast data…";}
            else if(line.StartsWith("Checking all")) {next=25;notice="Verifying 19 Dreamcast tracks and installed artwork…";}
            else if(line.StartsWith("Checking your Windows")) {next=2;notice="Checking your Windows disc…";}
            else if(line.StartsWith("Checking disc")) {next=4;notice="Checking your Dreamcast disc…";}
            else if(line.StartsWith("Build directory")) {next=51;notice="Preparing native code from your disc…";}
            else if(line.StartsWith("Compiling")) {next=config.textures=="dreamcast"?73:62;notice="Building your player. This can take a few minutes…";}
            else if(line.StartsWith("Building optional")) {next=76;notice="Comparing Dreamcast and Windows artwork…";}
            else if(line.StartsWith("Packaged player")) {next=99;notice="Saving your settings…";}
            progress=Math.Max(next,progress);
            Invalidate();
        }
        void Run(string command,bool play,string dest) {
            if(busy || inGame)return;
            busy=true;error=false;matched=0;progress=command=="status"?0:1;
            notice=command=="status"?"Looking for your player…":command=="verify"?"Checking files…":
                command=="create"?"Opening included tools…":"Applying settings…";
            Append(notice);
            Invalidate();
            string input=new JavaScriptSerializer().Serialize(new {
                action=command,folder=dest,disc=disc,windows=windows,settings=config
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
                Post(()=>Finished(command,state,fault,play));
            });
        }
        void Finished(string command,Result state,string fault,bool play) {
            busy=false;
            if(!String.IsNullOrEmpty(fault) || state==null || state.settings==null || state.packs==null ||
               (command!="status" && !state.installed)) {
                Problem(fault);return;
            }
            bool changed=installed && !state.installed;
            folder=state.folder;installed=state.installed;extracted=state.extracted;
            packs=state.packs;
            if(command!="verify" && (installed || changed))config=state.settings;
            if(installed && command!="verify"){disc="";windows="";}
            if(changed)windows="";
            Ready();
            if(command=="create")notice="Setup complete. Your player is ready.";
            if(command=="save")notice="Settings saved. Your player is ready.";
            if(command=="verify")notice=extracted?"All 19 track hashes match. Player and artwork files are present.":"Player files and direct disc path checked.";
            if(!String.IsNullOrEmpty(state.warning))notice=state.warning;
            Append(notice);
            if(page=="home")focused=installed?"primary":disc==""?"disc":"primary";
            if(installed && play)StartPlayer();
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
