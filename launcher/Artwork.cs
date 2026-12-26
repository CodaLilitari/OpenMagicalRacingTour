// Original vector art for the setup program. No disc artwork or external fonts.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;

namespace Racing {
    internal static class Art {
        public const int W = 960, H = 688;
        public static Color C(int rgb) { return Color.FromArgb(255, Color.FromArgb(rgb)); }
        static readonly double Tau = Math.PI * 2;
        public static void Quality(Graphics g) {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
        }
        public static GraphicsPath Round(RectangleF b, float r) {
            GraphicsPath p = new GraphicsPath();
            float d = Math.Min(2*r, Math.Min(b.Width, b.Height));
            if (d <= 0) { p.AddRectangle(b); return p; }
            p.AddArc(b.X,b.Y,d,d,180,90); p.AddArc(b.Right-d,b.Y,d,d,270,90);
            p.AddArc(b.Right-d,b.Bottom-d,d,d,0,90); p.AddArc(b.X,b.Bottom-d,d,d,90,90);
            p.CloseFigure();
            return p;
        }
        public static void Panel(Graphics g, RectangleF b, float radius, Color top, Color bottom, Color line) {
            using (GraphicsPath path = Round(b,radius))
            using (var grad = new LinearGradientBrush(b,top,bottom,90f))
            using (var edge = new Pen(line,1.4f)) { g.FillPath(grad,path); g.DrawPath(edge,path); }
        }
        public static void Line(Graphics g, Color c, float width, float x, float y, float x2, float y2) {
            using (var p = new Pen(c,width)) { g.DrawLine(p,x,y,x2,y2); }
        }
        public static void Dot(Graphics g, Color c, float x, float y, float r) {
            using (var b = new SolidBrush(c)) g.FillEllipse(b,x-r,y-r,r*2,r*2);
        }
        static void Glow(Graphics g, Color c, float x, float y, float rx, float ry) {
            using (var p = new GraphicsPath()) {
                p.AddEllipse(x-rx,y-ry,rx*2,ry*2);
                using (var b = new PathGradientBrush(p)) {
                    b.CenterColor = c;
                    b.SurroundColors = new[]{Color.FromArgb(0,c)};
                    g.FillPath(b,p);
                }
            }
        }
        public static void Star(Graphics g, Color c, float x, float y, float r) {
            PointF[] points = new PointF[8];
            for (int i=0; i<8; i++) {
                float d = (i%2 == 0 ? r : .28f*r);
                points[i] = new PointF(x + (float)Math.Cos(i*Tau/8)*d*.78f,y+(float)Math.Sin(i*Tau/8)*d);
            }
            using (var b = new SolidBrush(c)) g.FillPolygon(b,points);
        }
        static void Firework(Graphics g, Random rnd, float x, float y, float size, Color main) {
            Glow(g,Color.FromArgb(85,main),x,y,size*1.45f,size*1.45f);
            for(int i=0;i<46;i++) {
                double a = i*Tau/46 + rnd.NextDouble()*.055;
                double mag = size * (.53 + rnd.NextDouble()*.48);
                Color color = (i%4==0) ? C(0xfff6bf) : main;
                for(int k=1;k<=11;k++) {
                    float t = k/11f;
                    float u = (float)(x+Math.Cos(a)*mag*t);
                    float v = (float)(y+Math.Sin(a)*mag*t + size*.16*t*t*t);
                    float r = (float)(.28+t*rnd.NextDouble()*.95);
                    if (k==11 && i%4==0) Star(g,C(0xfffbe8),u,v,3.4f);
                    else Dot(g,Color.FromArgb(75+k*15,color),u,v,r);
                }
            }
            Star(g,C(0xfffdcf),x,y,4);
        }
        static void Wheel(Graphics g, float x, float y, float r) {
            using(var p = new Pen(C(0x19164a),4))
            using(var l = new Pen(C(0xff86c8),1.25f)) {
                g.DrawEllipse(p,x-r,y-r,2*r,2*r);
                g.DrawEllipse(l,x-r,y-r,2*r,2*r);
                g.DrawEllipse(l,x-r+5,y-r+5,2*r-10,2*r-10);
                Line(g,C(0x161646),6,x-24,y+64,x,y-5);
                Line(g,C(0x161646),6,x+24,y+64,x,y-5);
                for(int i=0;i<18;i++) {
                    float u=x+(float)Math.Cos(Tau*i/18)*r;
                    float v=y+(float)Math.Sin(Tau*i/18)*r;
                    Line(g,Color.FromArgb(155,C(0xffb3ce)),1,x,y,u,v);
                    Dot(g,C(0x211450),u,v+2,4.5f);
                    Dot(g,i%2==0?C(0xffc445):C(0x68f9fb),u,v+2,2.7f);
                }
                Dot(g,C(0xffbd41),x,y,6);
                Star(g,Color.White,x,y,7);
            }
        }
        static void Turret(Graphics g, float x, float y, float w, float h, bool flag) {
            using (var b = new LinearGradientBrush(new RectangleF(x-w,y-18,2*w,196),C(0x633eaf),C(0x081342),90f))
            using (var p = new SolidBrush(C(0x241657)))
            using (var orange = new SolidBrush(C(0xffae35))) {
                g.FillRectangle(b,x-w*.5f,y,w,198-y);
                g.FillRectangle(p,x-w*.59f,y,w*1.18f,4);
                g.FillPolygon(p,new PointF[]{new PointF(x-w*.68f,y),new PointF(x,y-h),new PointF(x+w*.68f,y)});
                Line(g,C(0xf691da),1.6f,x-w*.67f,y,x,y-h);
                if (flag) {
                    Line(g,C(0xffe1a0),1.5f,x,y-h,x,y-h-16);
                    g.FillPolygon(orange,new PointF[]{new PointF(x,y-h-16),new PointF(x+15,y-h-11),new PointF(x,y-h-8)});
                }
                for (float j=y+10;j<177;j+=14)
                    for(float a=x-w*.3f;a<=x+w*.34f;a+=w*.3f) {
                        g.FillRectangle(orange,a-1,j-2,2,5);
                        Dot(g,C(0xffefbc),a,j-2,1);
                    }
            }
        }
        static float RailY(float x) {
            double d=(x-567)/375;
            return (float)(140-52*Math.Sin(d*Tau*1.16+0.11)*Math.Sin(d*4.4+.4)+18*Math.Cos(d*11));
        }
        static void Coaster(Graphics g) {
            Color deep=C(0x11133f);
            for(int x=499;x<W+6;x+=13) {
                float y=RailY(x);
                Line(g,deep,3,x,y,x,186);
                Line(g,deep,2,x,y+3,x+13,178);
                Line(g,deep,2,x+13,RailY(x+13)+3,x,178);
            }
            for(int x=499;x<W+1;x+=2) {
                float y=RailY(x), next=RailY(x+2);
                Line(g,deep,6,x,y,x+2,next);
                Line(g,C(0xff787f),1.6f,x,y-2,x+2,next-2);
                if (x%6==1) Dot(g,C(0xffea8d),x,y-2,1.5f);
            }
        }
        static void Checks(Graphics g, float x, float y, float cell, int cols, int rows) {
            for(int i=0;i<cols;i++) for(int j=0;j<rows;j++) {
                if((i+j)%2!=0) continue;
                float a=x+i*cell-j*cell*.29f;
                float b=y+j*cell;
                using(var p=new SolidBrush(Color.FromArgb(175-i*110/cols,C(0xb3efff))))
                    g.FillPolygon(p,new PointF[]{new PointF(a,b),new PointF(a+cell,b),
                        new PointF(a+cell*.71f,b+cell),new PointF(a-.29f*cell,b+cell)});
            }
        }
        static void Word(Graphics g, string text, float x, float y, float width, float height, bool amber) {
            using(var f=new FontFamily("Arial Black"))
            using(var path=new GraphicsPath()) {
                path.AddString(text,f,(int)FontStyle.Regular,76,new PointF(0,0),StringFormat.GenericTypographic);
                var box=path.GetBounds();
                using(var mat=new Matrix(width/box.Width,0,-.25f*height/box.Height,height/box.Height,
                        x-box.Left*width/box.Width+box.Bottom*.25f*height/box.Height,y-box.Top*height/box.Height))
                    path.Transform(mat);
                using (var stroke=new Pen(C(0x0a0f43),9)) {
                    stroke.LineJoin=LineJoin.Round;
                    for(int n=5;n>=0;n--) {
                        var old=g.Save(); g.TranslateTransform(-n*.36f,n);
                        stroke.Color=n>0?C(0x0b123e):C(0x1d1864);
                        g.DrawPath(stroke,path);g.FillPath(Brushes.MidnightBlue,path);
                        g.Restore(old);
                    }
                    stroke.Width=3.4f;
                    stroke.Color=amber?C(0xb93934):C(0x155dc8);
                    g.DrawPath(stroke,path);
                }
                using (var b=new LinearGradientBrush(new RectangleF(x,y-1,width,height+3),Color.White,Color.White,90f)) {
                    b.InterpolationColors=new ColorBlend {
                        Positions=new[]{0f,.41f,.47f,1f},
                        Colors=amber ? new[]{C(0xfffdb5),C(0xffe251),C(0xffcb2c),C(0xff842e)} :
                                      new[]{C(0xffffff),C(0xf7ffff),C(0xcbf6ff),C(0x5fcfff)}
                    };
                    g.FillPath(b,path);
                }
                using(var outline=new Pen(amber?C(0xffeb9a):C(0xddfaff),1.45f)){
                    outline.LineJoin=LineJoin.Round;g.DrawPath(outline,path);
                }
            }
        }
        public static Bitmap Banner(int scale) {
            var image=new Bitmap(W*scale,185*scale);
            using (var g=Graphics.FromImage(image)) {
                Quality(g);g.ScaleTransform(scale,scale);
                var sky=new RectangleF(0,0,W,186);
                using(var bg=new LinearGradientBrush(sky,C(0x090f3e),C(0x3769ca),90f)) g.FillRectangle(bg,sky);
                Glow(g,C(0x893ca4),730,154,524,190);
                Glow(g,C(0xf97087),758,170,348,105);
                Glow(g,C(0xffba4a),725,168,212,63);
                var rng=new Random(741);
                for(int k=0;k<210;k++) {
                    int x=rng.Next(960),y=rng.Next(161);
                    Dot(g,Color.FromArgb(rng.Next(76,251),Color.White),x,y,(float)rng.NextDouble()*1.35f);
                }
                Firework(g,rng,596,61,54,C(0x5de8ff));
                Firework(g,rng,823,80,69,C(0xffb35e));
                Firework(g,rng,706,46,29,C(0xff77dd));
                Wheel(g,883,127,42);
                Turret(g,698,136,39,27,false);
                Turret(g,725,109,35,46,true);
                Turret(g,754,124,26,33,false);
                Turret(g,768,125,25,38,true);
                Turret(g,737,131,40,27,false);
                Turret(g,674,149,22,23,true);
                Turret(g,794,145,19,24,false);
                Turret(g,617,148,29,29,true);
                Coaster(g);
                for(int k=0;k<96;k++) Dot(g,C(0x0b1539),k*11,185,rng.Next(6,16));
                using (var dark=new LinearGradientBrush(new RectangleF(0,0,653,185),C(0x0b1852),Color.Transparent,0f)) {
                    dark.InterpolationColors=new ColorBlend {Positions=new[]{0f,.60f,1f},
                        Colors=new[]{Color.FromArgb(220,C(0x101c55)),Color.FromArgb(214,C(0x092364)),Color.FromArgb(0,C(0x091751))}};
                    g.FillRectangle(dark,0,0,652,185);
                }
                var state=g.Save(); g.TranslateTransform(24,14);g.RotateTransform(-3.5f);
                Checks(g,414,63,15,9,3);Checks(g,15,68,14,4,3);
                for (int k=0;k<3;k++) {
                    Line(g,C(0x58d7ff),3,21+k*6,48-k*7,138,48-k*7);
                    Line(g,C(0xffad28),3,412,116+k*7,530-9*k,116+k*7);
                }
                Word(g,"MAGICAL",73,22,333,57,false);
                Word(g,"RACING TOUR",14,86,469,58,true);
                Star(g,Color.White,123,24,9);
                Star(g,C(0xfffaac),421,87,9);
                Star(g,Color.White,371,15,5);
                Star(g,Color.White,50,128,7);
                g.Restore(state);
                Line(g,C(0x0c1437),6,0,183,960,183);
                Line(g,C(0x56edff),2,0,183,960,183);
            }
            return image;
        }
        public static Bitmap Badge(int n) {
            Bitmap icon=new Bitmap(n,n);
            using (var g=Graphics.FromImage(icon)) {
                Quality(g); g.ScaleTransform(n/128f,n/128f);
                Panel(g,new RectangleF(5,5,118,118),31,C(0x385bdd),C(0x12184b),C(0x58ecff));
                Checks(g,24,77,14,7,2);
                using(var p=new GraphicsPath()){
                    var pts=new PointF[10];
                    for(int i=0;i<10;i++){
                        var a=i*Tau/10-1.39;
                        double d=(i%2==0)?46:24;
                        pts[i]=new PointF(65+(float)(d*Math.Cos(a)),58+(float)(d*Math.Sin(a)));
                    }
                    p.AddPolygon(pts);
                    using(var pen=new Pen(C(0x081335),9)){pen.LineJoin=LineJoin.Round;g.DrawPath(pen,p);}
                    using(var b=new LinearGradientBrush(new RectangleF(10,9,99,92),C(0xfffb8c),C(0xff8025),90f))g.FillPath(b,p);
                    using(var pen=new Pen(C(0xffebac),3)){pen.LineJoin=LineJoin.Round;g.DrawPath(pen,p);}
                }
                Star(g,Color.White,45,45,10);
            }
            return icon;
        }
    }
}
