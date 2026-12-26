using System;
using System.Drawing;
using System.IO;
using System.Drawing.Imaging;
using System.Windows.Forms;
namespace Racing {
    internal sealed partial class Window {
        void Shot(string n) {
            using(var b=new Bitmap(W,H)) {
                using(var g=Graphics.FromImage(b)) Render(g);
                b.Save(Path.Combine("previews",n+".png"),ImageFormat.Png);
            }
        }
        internal void Generate() {
            folder=@"D:\Games\MagicalRacing-v0.1.0";
            Shot("first");
            disc=@"D:\Discs\Magical Racing Tour.chd";
            windows=@"D:\Discs\WDWQMRT_UK.ISO";config.textures="detail";Ready();
            Shot("selected");
            page="options";config.coach=true;config.msaa=4;Shot("settings");
            page="home";busy=true;matched=14;
            Report("  root  PRACE2   : paired ");Shot("progress");
            disc="";windows="";busy=false;installed=true;extracted=true;packs["detail"]=334;
            Ready();Shot("ready");
        }
    }
    static class Preview {
        [STAThread]
        static void Main(string[] args){
            foreach(int n in new[]{16,24,32,48,64,128,256})
                using(var icon=Art.Badge(n))icon.Save(n+".png",ImageFormat.Png);
            if(args.Length!=1 || args[0]!="previews")return;
            Directory.CreateDirectory("previews");
            Application.EnableVisualStyles();
            using(Window f=new Window())f.Generate();
        }
    }
}
