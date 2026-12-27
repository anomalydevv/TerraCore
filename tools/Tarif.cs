using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Drawing.Imaging;
using System.Collections.Generic;
using System.Reflection;
using System.Windows.Forms;

class Tarif : Form {
    class Entry {
        public int id,count;
        public string name;
        public int[] grid;
        public Bitmap icon;
        public override string ToString(){return name;}
    }
    readonly Dictionary<int,Entry> items=new Dictionary<int,Entry>();
    readonly ListBox list=new ListBox();
    readonly TextBox find=new TextBox();
    readonly Button[] cells=new Button[10];
    readonly int[] ids=new int[10];
    readonly NumericUpDown count=new NumericUpDown();
    readonly Label note=new Label();
    readonly ToolTip tip=new ToolTip();
    readonly Color bg=Color.FromArgb(21,31,35), slate=Color.FromArgb(42,62,67), gold=Color.FromArgb(255,192,112);
    int size=3;
    Button toggle;
    T Put<T>(T c,string text,int x,int y,int w,int h) where T:Control {
        c.SetBounds(x,y,w,h); c.Text=text; c.ForeColor=Color.WhiteSmoke;
        c.BackColor=slate; Controls.Add(c); return c;
    }
    Button Act(string title,int x,int y,int w,Action fn) {
        var b=Put(new Button(),title,x,y,w,46);
        b.FlatStyle=FlatStyle.Flat; b.FlatAppearance.BorderSize=0;
        b.Click+=delegate{fn();};return b;
    }
    Entry Selected {get{return list.SelectedItem as Entry;}}
    void Filter(){
        list.BeginUpdate();list.Items.Clear();
        foreach(var e in items.Values.OrderBy(v=>v.name))
            if((e.name+" "+e.id).IndexOf(find.Text.Trim(),StringComparison.CurrentCultureIgnoreCase)>=0)list.Items.Add(e);
        list.EndUpdate();
        if(list.Items.Count>0)list.SelectedIndex=0;
        note.Text=list.Items.Count==0?"Eşya bulunamadı. Aramayı değiştir.":"Soldan eşya seç ve bir yuvaya tıkla. Sağ tık yuvayı temizler.";
    }
    void SetCell(int n,int id){
        ids[n]=id;
        cells[n].Image=id==0?null:items[id].icon;
        string name=id==0?"Boş":items[id].name;
        tip.SetToolTip(cells[n],name);
        cells[n].AccessibleName=(n==9?"Ürün":"Yuva "+(n+1))+" "+name;
    }
    void LayoutGrid(){
        toggle.Text=size==3?"2 × 2’ye geç":"3 × 3’e geç";
        for(int i=0;i<9;i++){
            cells[i].Visible=i%3<size && i/3<size;
            cells[i].Location=new Point(343+i%3*96+(3-size)*48,169+i/3*96+(3-size)*48);
        }
    }
    void LoadRecipe(Entry e){
        if(e==null)return;
        if(e.grid.Length==0){note.Text=e.name+" • Bu eşya çalışma masasında üretilmez.";return;}
        size=3;
        for(int i=0;i<9;i++) SetCell(i,e.grid[i]);
        SetCell(9,e.id); count.Value=e.count; LayoutGrid();
        note.Text=e.name+" • Mevcut tarif açıldı. Değişiklikler yalnızca görsele uygulanır.";
    }
    Tarif(){
        Text="TerraCore   /   Tarif atölyesi";BackColor=bg;
        Font=new Font("Segoe UI",10); ClientSize=new Size(888,598);
        FormBorderStyle=FormBorderStyle.FixedSingle; MaximizeBox=false;
        StartPosition=FormStartPosition.CenterScreen;
        var a=Assembly.GetExecutingAssembly();
        using(var png=a.GetManifestResourceStream("icons"))
        using(var atlas=new Bitmap(png))
        using(var data=new StreamReader(a.GetManifestResourceStream("items"))){
            string line;
            while((line=data.ReadLine())!=null){
                var r=line.Split('\t');int id=int.Parse(r[0]);
                items[id]=new Entry{id=id,name=r[1],count=r.Length==2?1:int.Parse(r[2]),grid=r.Skip(3).Select(int.Parse).ToArray(),
                    icon=atlas.Clone(new Rectangle(id%16*64,id/16*64,64,64),PixelFormat.Format32bppArgb)};
            }
        }
        Put(new Label(),"EŞYALAR    /    "+items.Count,20,20,270,24).BackColor=bg;
        Put(find,"",20,52,278,32).AccessibleName="Eşya ara";
        tip.SetToolTip(find,"Ad veya numara ile ara");
        find.TextChanged+=delegate{Filter();};
        Put(list,"",20,92,278,425); list.IntegralHeight=false;
        list.DrawMode=DrawMode.OwnerDrawFixed;list.ItemHeight=46;
        list.DrawItem+=(s,e)=>{
            if(e.Index<0)return;
            var it=(Entry)list.Items[e.Index];
            e.Graphics.FillRectangle(e.Index==list.SelectedIndex?Brushes.Teal:Brushes.DarkSlateGray,e.Bounds);
            e.Graphics.DrawImage(it.icon,4,e.Bounds.Top+1,44,44);
            TextRenderer.DrawText(e.Graphics,it.name,Font,new Rectangle(53,e.Bounds.Top,201,46),Color.White,TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);
            e.DrawFocusRectangle();
        };
        list.DoubleClick+=delegate{LoadRecipe(Selected);};
        Act("Seçilenin tarifini aç",20,530,278,()=>LoadRecipe(Selected));
        Put(new Label(),"TARİF ATÖLYESİ",343,19,450,35).Font=new Font("Segoe UI",15,FontStyle.Bold);
        toggle=Act("",343,71,145,()=>{size=5-size;LayoutGrid();note.Text="Gizlenen yuvalar görsele eklenmez.";});
        Act("Temizle",502,71,118,()=>{for(int i=0;i<10;i++) SetCell(i,0);count.Value=1;});
        Put(new Label(),"MALZEMELER",343,137,220,23).BackColor=bg;
        Put(new Label(),"ÜRÜN",708,222,110,28).BackColor=bg;
        Put(new Label(),"→",643,280,54,48).Font=new Font("Segoe UI",21);
        for(int i=0;i<10;i++){
            int n=i;
            var b=cells[i]=Act("",708,262,91,()=>{if(Selected!=null)SetCell(n,Selected.id);});
            b.Height=91;b.FlatAppearance.BorderSize=2;b.FlatAppearance.BorderColor=i==9?gold:Color.FromArgb(71,94,97);
            b.MouseUp+=(s,e)=>{if(e.Button==MouseButtons.Right)SetCell(n,0);};
            b.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Delete)SetCell(n,0);};
            SetCell(n,0);
        }
        Put(count,"",708,367,91,32); count.Maximum=128;count.Minimum=1;count.AccessibleName="Ürün adedi";
        Put(note,"",343,465,517,55).BackColor=bg;
        var save=Act("PNG olarak kaydet",343,530,510,SavePicture);save.BackColor=gold;save.ForeColor=bg;
        LayoutGrid();Filter();
    }
    Bitmap Picture(){
        var image=new Bitmap(1080,680);
        using(var g=Graphics.FromImage(image))
        using(var title=new Font("Segoe UI",19,FontStyle.Bold))
        using(var label=new Font("Segoe UI",11))
        using(var brush=new SolidBrush(slate))
        using(var accent=new SolidBrush(gold))
        using(var align=new StringFormat{Alignment=StringAlignment.Center,LineAlignment=StringAlignment.Center}){
            g.Clear(bg);
            g.DrawString("TERRACORE    /    "+size+" × "+size+"    TARİF",title,accent,48,31);
            for(int i=0;i<10;i++){
                if(i<9 && (i%3>=size || i/3>=size))continue;
                int x=i==9?808:48+198*(i%3)+99*(3-size),y=i==9?280:96+181*(i/3)+90*(3-size);
                g.FillRectangle(brush,x,y,188,171);
                if(ids[i]==0)continue;
                Entry it=items[ids[i]];
                g.DrawImage(it.icon,x+43,y+6,102,102);
                g.DrawString(it.name,label,Brushes.White,new RectangleF(x+2,y+108,184,56),align);
            }
            g.DrawString("→",title,accent,696,337);
            g.DrawString("ÜRÜN   × "+count.Value,title,accent,807,222);
        }
        return image;
    }
    void SavePicture(){
        if(ids[9]==0 || !Enumerable.Range(0,9).Any(i=>i%3<size && i/3<size && ids[i]!=0)){
            note.Text="En az bir malzeme ve sağdaki ürün yuvasını doldur.";return;
        }
        using(var d=new SaveFileDialog{Filter="PNG görseli|*.png",FileName="Tarif-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+".png"}){
            if(d.ShowDialog()!=DialogResult.OK)return;
            try{using(var img=Picture()) img.Save(d.FileName,ImageFormat.Png);note.Text="Görsel kaydedildi. "+d.FileName;}
            catch(Exception e){note.Text="Kaydedilemedi. "+e.Message;}
        }
    }
    [STAThread] static int Main(string[] args){
        Application.EnableVisualStyles();
        using(var form=new Tarif()){
            if(args.Contains("--test")){
                foreach(var e in form.items.Values)form.LoadRecipe(e);
                form.LoadRecipe(form.items[213]);
                using(var img=form.Picture())img.Save("build/tarif3.png",ImageFormat.Png);
                form.LoadRecipe(form.items[207]);form.size=2;form.LayoutGrid();
                using(var img=form.Picture())img.Save("build/tarif2.png",ImageFormat.Png);
                return form.items.Count==187?0:1;
            }
            Application.Run(form);return 0;
        }
    }
}
