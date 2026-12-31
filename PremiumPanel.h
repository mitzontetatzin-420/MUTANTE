#pragma once
// Native implementation of the approved Natural Waves interface.
namespace nw {
static const Colour bg{0xff0b0d10}, panel{0xff191d21}, edge{0xff34383c},
    acid{0xffc7f566}, violet{0xffae96ff}, ink{0xffe8e9df}, muted{0xff858b91},
    orange{0xffed9c68};
static Font font(float size, bool heavy=false) {
  return Font(FontOptions(size, heavy ? Font::bold : Font::plain));
}
class DialLook final : public LookAndFeel_V4 {
public:
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float value,
      float start,float end,Slider& slider) override {
    auto colour=slider.findColour(Slider::rotarySliderFillColourId);
    auto b=Rectangle<float>(float(x),float(y),float(w),float(h)).reduced(5);
    float radius=std::min(b.getWidth(),b.getHeight())*.5f;
    if(radius<7)return;
    auto c=b.getCentre();float ring=radius-3, a=start+(end-start)*value;
    auto arc=[&](float from,float to,Colour col,float thick){
      if(to<=from)return;
      Path p;p.addCentredArc(c.x,c.y,ring,ring,0,from,to,true);
      g.setColour(col);g.strokePath(p,PathStrokeType(thick,PathStrokeType::curved,PathStrokeType::rounded));
    };
    arc(start,end,Colour(0xff30363a),3.5f);
    arc(start,a,colour,3.5f);
    float r=radius-8;
    Rectangle<float> body(c.x-r,c.y-r,2*r,2*r);
    g.setColour(Colours::black.withAlpha(.65f));g.fillEllipse(body.translated(0,2));
    g.setGradientFill(ColourGradient(Colour(0xff485055),body.getX(),body.getY(),
      Colour(0xff171b1f),body.getRight(),body.getBottom(),false));
    g.fillEllipse(body);
    g.setColour(Colour(0xff565d61));g.drawEllipse(body,.75f);
    for(float q=r-3;q>3;q-=3){
      g.setColour(Colours::white.withAlpha(.025f));
      g.drawEllipse(c.x-q,c.y-q,q*2,q*2,.65f);
    }
    auto p=[&](float rad){return Point<float>(c.x+std::sin(a)*rad,c.y-std::cos(a)*rad);};
    g.setColour(ink);g.drawLine(Line<float>(p(r-3),p(r-12)),2);
  }
};
}
class Panel final : public AudioProcessorEditor, private Timer {
  Mutante& m;
  nw::DialLook look;
  Slider dial[19];
  std::unique_ptr<Tree::SliderAttachment> links[19];
  int bank=0,page=0,selected=8;
  float pulse=0,angle=0;
  Point<int> hover{-1,-1};
  std::array<Rectangle<int>,19> dialBounds{};
  static constexpr int W=1160,H=818, gx=192, gy=405, dx=59, dy=32, pw=54, ph=27;
  enum Op{Mutation,Rewind,Copy,Freeze,Run,Capture,Pads, BankA,BankB, Page0,Page1,Page2,Page3};
  std::array<Rectangle<int>,13> buttons{{
    {386,307,126,28},{519,307,106,28},{386,366,79,26},{925,24,100,34},{1034,24,108,34},
    {632,307,120,28},{1029,366,113,26},{218,366,80,26},{304,366,76,26},
    {497,366,88,26},{591,366,88,26},{685,366,88,26},{779,366,88,26}}};
  float get(const char* k)const{return m.state.getRawParameterValue(k)->load();}
  void connect(int i,String key){
    links[i].reset();
    links[i]=std::make_unique<Tree::SliderAttachment>(m.state,key,dial[i]);
    auto& d=dial[i];
    d.setTitle(key.toUpperCase());
    if(i==13){
      d.textFromValueFunction=[](double v){return MidiMessage::getMidiNoteName(int(v),true,true,3);};
      d.valueFromTextFunction=[](const String& str){
        for(int n=24;n<=60;n++)if(str.trim().equalsIgnoreCase(MidiMessage::getMidiNoteName(n,true,true,3)))return double(n);
        return double(str.getIntValue());
      };
    }else if(i==18){
      d.textFromValueFunction=[](double v){return String(int(v))+" ST";};
      d.valueFromTextFunction=[](const String& str){return double(str.getIntValue());};
    }else{
      d.textFromValueFunction=[](double v){return String(roundToInt(v*100))+"%";};
      d.valueFromTextFunction=[](const String& str){double v=str.getDoubleValue();return str.containsChar('%')||v>1.?v*.01:v;};
    }
    d.updateText();
  }
  void select(int j){
    selected=j;
    for(int i=0;i<5;i++)connect(14+i,id(j,i));
  }
  void timerCallback() override {
    pulse=std::max(m.meter.load(),pulse*.83f);
    if(get("freeze")<.5f)angle=std::fmod(angle+.012f+std::min(.05f,pulse*.06f),1.f);
    repaint();
  }
  static void text(Graphics& g,String s,Rectangle<int> b,Colour col=nw::ink,float size=12,
                   bool heavy=true,Justification j=Justification::centred){
    g.setFont(nw::font(size,heavy));g.setColour(col);g.drawFittedText(s,b,j,1);
  }
  static void rect(Graphics& g,Rectangle<int> r,Colour c,float rad=4){
    g.setColour(c);g.fillRoundedRectangle(r.toFloat(),rad);
  }
  static void surface(Graphics& g,Rectangle<int> r){
    auto a=r.toFloat();
    g.setGradientFill(ColourGradient(Colour(0xff1b1f23),a.getX(),a.getY(),Colour(0xff101215),a.getRight(),a.getBottom(),false));
    g.fillRoundedRectangle(a,8);
    g.setColour(nw::edge);g.drawRoundedRectangle(a,8,1);
  }
  void button(Graphics& g,Rectangle<int> r,String label,bool on=false,Colour tint=nw::acid){
    bool over=r.contains(hover);
    auto a=r.toFloat();
    auto top=on?tint:Colour(0xff2c3135);
    auto bottom=on?tint.darker(.24f):Colour(0xff191e21);
    if(over){top=top.brighter(.12f);bottom=bottom.brighter(.12f);}
    g.setGradientFill(ColourGradient(top,a.getX(),a.getY(),bottom,a.getX(),a.getBottom(),false));
    g.fillRoundedRectangle(a,4);
    g.setColour(on?tint.brighter(.22f):Colour(0xff454b4e));g.drawRoundedRectangle(a,4,.8f);
    text(g,label,r,on?nw::bg:nw::ink,10);
  }
  void header(Graphics& g,Rectangle<int> r,String title,String desc,Colour color=nw::muted){
    text(g,title,{r.getX()+13,r.getY()+6,r.getWidth()/2,25},nw::ink,13,true,Justification::centredLeft);
    text(g,desc,{r.getCentreX(),r.getY()+6,r.getWidth()/2-11,25},color,10,false,Justification::centredRight);
    g.setColour(nw::edge);g.drawHorizontalLine(r.getY()+38,float(r.getX()+1),float(r.getRight()-1));
  }
  void step(Graphics& g,Rectangle<int> r,bool active,bool downbeat,bool current,bool outside,String note,bool muted){
    auto color=bank?nw::violet:nw::acid;
    auto top=active?color:downbeat?Colour(0xff31383b):Colour(0xff262b2f);
    auto bottom=active?color.darker(.44f):Colour(0xff191e21);
    auto edge=active?color.brighter(.18f):downbeat?Colour(0xff51575b):Colour(0xff383d41);
    if(r.contains(hover)){top=top.brighter(.20f);bottom=bottom.brighter(.18f);}
    if(outside){top=top.interpolatedWith(nw::bg,.68f);bottom=bottom.interpolatedWith(nw::bg,.68f);edge=edge.interpolatedWith(nw::bg,.68f);}
    if(muted){top=top.interpolatedWith(nw::bg,.30f);bottom=bottom.interpolatedWith(nw::bg,.30f);}
    auto f=r.toFloat();g.setGradientFill(ColourGradient(top,f.getX(),f.getY(),bottom,f.getX(),f.getBottom(),false));
    g.fillRoundedRectangle(f,3);g.setColour(edge);g.drawRoundedRectangle(f,3,.8f);
    if(note.isNotEmpty())text(g,note,r,active&&!outside?nw::bg:nw::muted,11,false);
    if(current){rect(g,{r.getX()+2,r.getBottom()-4,r.getWidth()-4,3},nw::orange,1);}
  }
  void core(Graphics& g){
    Rectangle<int> r(386,124,366,96);
    rect(g,r,Colour(0xff0b1111),6);
    g.setColour(Colour(0xff2f4037));g.drawRoundedRectangle(r.toFloat(),6,1);
    Graphics::ScopedSaveState saved(g);g.reduceClipRegion(r.reduced(2));
    for(int x=r.getX()+8;x<r.getRight();x+=20){g.setColour(Colour(0xff1c2925));g.drawVerticalLine(x,float(r.getY()),float(r.getBottom()));}
    for(int y=r.getY()+5;y<r.getBottom();y+=20){g.setColour(Colour(0xff1c2925));g.drawHorizontalLine(y,float(r.getX()),float(r.getRight()));}
    const float chaos=get("chaos"),morph=get("morph");
    for(int j=0;j<9;j++){
      Path p;
      for(int k=0;k<=150;k++){
        float a=float(tau*k/150);
        float rad=12+j*3.3f+float(wave(a*5/tau+angle*1.4f+j*.04))* (4+chaos*7+std::min(10.f,pulse*12))
          +float(wave(a*3/tau-angle*2))*morph*4;
        Point<float> pt(float(r.getCentreX())+std::cos(a+angle*.3f)*rad*1.8f,
                        float(r.getCentreY())+std::sin(a+angle*.3f)*rad*.91f);
        if(k==0)p.startNewSubPath(pt);else p.lineTo(pt);
      }
      auto c=j%3==0?nw::acid:nw::violet;
      g.setColour(c.withAlpha(.09f));g.strokePath(p,PathStrokeType(3.2f));
      g.setColour(c.withAlpha(.72f));g.strokePath(p,PathStrokeType(.9f));
    }
    text(g,"VARIATION "+String(m.variation.load()).paddedLeft('0',2),{r.getX()+10,r.getY()+6,130,16},nw::muted,9,false,Justification::centredLeft);
    text(g,get("freeze")>.5f?"FROZEN":"ACTIVE",{r.getRight()-83,r.getY()+6,73,16},get("freeze")>.5f?nw::violet:nw::acid,9,false,Justification::centredRight);
  }
public:
  explicit Panel(Mutante& proc):AudioProcessorEditor(proc),m(proc){
    // Each physical dial remains attached to its original parameter ID.
    int synth[]={6,5,7,11,12,13}, center[]={0,2,8}, fx[]={3,4,9,10};
    for(int i=0;i<6;i++)dialBounds[synth[i]]={35+(i%3)*107,133+(i/3)*104,94,80};
    for(int i=0;i<3;i++)dialBounds[center[i]]={411+i*110,238,94,66};
    for(int i=0;i<4;i++)dialBounds[fx[i]]={817+(i%2)*155,133+(i/2)*104,130,80};
    for(int i=0;i<5;i++)dialBounds[14+i]={194+i*112,731,90,65};
    dialBounds[1]={1041,729,92,67};
    for(int i=0;i<19;i++){
      auto& d=dial[i];addAndMakeVisible(d);d.setLookAndFeel(&look);
      d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      d.setTextBoxStyle(Slider::TextBoxBelow,false,68,15);
      d.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
      d.setColour(Slider::textBoxTextColourId,nw::muted);
      d.setColour(Slider::rotarySliderFillColourId,(i==1||i==0||i==2||i==8||i==3||i==4||i==9||i==10)?nw::acid:nw::violet);
      d.setRotaryParameters(float(MathConstants<double>::pi*1.25),float(MathConstants<double>::pi*2.75),true);
      if(i<14){connect(i,knobs[i]);d.setTooltip(String(knobs[i]).toUpperCase());}
      else d.setTooltip(String(channel[i-14]).toUpperCase());
      d.setBounds(dialBounds[i]);
    }
    select(8);setSize(W,H);startTimerHz(24);
  }
  ~Panel() override{stopTimer();for(auto& d:dial)d.setLookAndFeel(nullptr);}
  void paint(Graphics& g) override{
    using namespace nw;
    g.setGradientFill(ColourGradient(Colour(0xff202327),0,0,bg,float(W),float(H),false));g.fillAll();
    // Header, physical emblem and transport.
    Path diamond;diamond.addRoundedRectangle(-15.f,-15.f,30.f,30.f,8.f);
    auto tr=AffineTransform::rotation(MathConstants<float>::pi * .25f).translated(39,38);
    diamond.applyTransform(tr);g.setColour(acid.withAlpha(.75f));g.strokePath(diamond,PathStrokeType(1.2f));
    for(int i=0;i<4;i++){Path p;p.addEllipse(31.f+i,30.f+i,16.f-i*2,16.f-i*2);g.setColour(acid.withAlpha(.58f));g.strokePath(p,PathStrokeType(.8f));}
    text(g,"M U T A N T E",{66,13,335,36},ink,33,true,Justification::centredLeft);
    text(g,"by Natural Waves",{68,48,260,16},acid,12,false,Justification::centredLeft);
    rect(g,{783,24,132,34},Colour(0xff14181b),5);g.setColour(m.hostPlaying.load()?acid:muted);g.fillEllipse(795,37,7,7);
    text(g,"SYNC",{805,24,43,34},muted,10);text(g,String(m.hostBpm.load(),1),{850,24,59,34},ink,15,false);
    button(g,buttons[Freeze],"FREEZE",get("freeze")>.5f,violet);
    button(g,buttons[Run],get("run")>.5f?"■ RUN":"▶ RUN",get("run")>.5f);
    Rectangle<int> left(18,78,344,270),mid(372,78,394,270),right(776,78,366,270);
    surface(g,left);surface(g,mid);surface(g,right);
    header(g,left,"GENESIS","SYNTHESIS",violet);header(g,mid,"CHAOS","DNA ENGINE",violet);header(g,right,"PULSE / FX","MODULATION");
    core(g);
    static constexpr const char* labels[]={"CHAOS","LEVEL","MORPH","SWING","MICRO","FM INDEX","CUTOFF","RESO","SYMBIOSIS","DELAY","DRIVE","LFO 1","LFO 2","ROOT","GAIN","CHANCE","TUNE","DECAY","LENGTH"};
    for(int i=0;i<19;i++){
      const auto b=dialBounds[i];
      text(g,labels[i],{b.getX()-3,b.getY()-17,b.getWidth()+6,17},muted,10,true);
    }
    button(g,buttons[Mutation],"✦ MUTATE",true);button(g,buttons[Rewind],"↶ REWIND");button(g,buttons[Capture],"DNA → A",false,violet);
    surface(g,{18,356,1124,345});
    text(g,"SEQUENCER",{30,365,180,28},ink,13,true,Justification::centredLeft);
    button(g,buttons[BankA],"BANK A",bank==0,violet);button(g,buttons[BankB],"BANK B",bank==1,violet);
    button(g,buttons[Copy],"A → B");button(g,buttons[Pads],get("pads")>.5f?"ALL PADS":"CH 10 PADS",get("pads")>.5f);
    for(int i=0;i<4;i++)button(g,buttons[Page0+i],String(i*16+1)+"–"+String((i+1)*16),page==i,violet);
    for(int k=0;k<16;k++)text(g,String(page*16+k+1).paddedLeft('0',2),{gx+k*dx,392,pw,12},k%4?muted:ink,9,false);
    const int s=m.cursor.load();const float root=get("root");
    for(int j=0;j<9;j++){
      auto row=m.row(j);bool mute=m.read(j,5)>.5f;
      int y=gy+j*dy;
      rect(g,{30,y,91,ph},selected==j?Colour(0xff29331f):Colour(0xff1b2023),3);
      rect(g,{30,y,3,ph},selected==j?acid:Colour(0xff444d50),1);
      text(g,String(names[j]).toUpperCase(),{38,y,60,ph},selected==j?acid:ink,10,true,Justification::centredLeft);
      text(g,String(j+1).paddedLeft('0',2),{100,y,18,ph},muted,9,false);
      button(g,{126,y,27,ph},"M",mute,violet);button(g,{158,y,27,ph},"L",row.locked,violet);
      for(int k=0;k<16;k++){
        int b=page*16+k;bool active=((bank?row.b:row.a)>>b)&1;
        String note=j==8?MidiMessage::getMidiNoteName(int(root+m.notes[b]->load()),true,true,3):String{};
        step(g,{gx+k*dx,y,pw,ph},active,k%4==0,s>=0&&s%row.length==b,b>=row.length,note,mute);
      }
    }
    surface(g,{18,709,804,94});surface(g,{832,709,310,94});
    text(g,"SELECTED VOICE",{32,719,145,14},muted,9,false,Justification::centredLeft);
    text(g,String(names[selected]).toUpperCase(),{32,735,146,30},acid,19,true,Justification::centredLeft);
    text(g,selected==8?"Shift / Alt  ·  pitch":"Mute / Lock  ·  pattern",{32,767,146,20},muted,10,false,Justification::centredLeft);
    text(g,"MASTER OUT",{846,722,174,18},muted,10,true,Justification::centredLeft);
    float db=Decibels::gainToDecibels(pulse,-60.f);
    text(g,pulse<.001f?"−∞ dB":String(db,1)+" dB",{846,743,174,20},acid,15,false,Justification::centredLeft);
    int count=int(std::clamp((db+60.f)/60.f,0.f,1.f)*17.f);
    for(int i=0;i<17;i++)rect(g,{846+i*10,771,7,7},i<count?(i>14?orange:acid):Colour(0xff29312e),2);
    text(g,"VST3  /  MUTANTE 0.5",{20,804,270,13},muted,9,false,Justification::centredLeft);
    text(g,"NATURAL WAVES",{890,804,252,13},muted,9,false,Justification::centredRight);
  }
  void mouseMove(const MouseEvent& ev)override{hover=ev.getPosition();repaint();}
  void mouseExit(const MouseEvent&)override{hover={-1,-1};repaint();}
  void mouseDown(const MouseEvent& ev) override{
    auto p=ev.getPosition();
    for(int i=0;i<int(buttons.size());i++)if(buttons[i].contains(p)){
      if(i>=Page0)page=i-Page0;
      else if(i==BankA||i==BankB)bank=i-BankA;
      else {
        const int actions[]={0,1,2,3,4,5,6};
        m.action(actions[i]);
        if(i==Mutation||i==Rewind||i==Copy)bank=1;
        if(i==Capture)bank=0;
      }
      repaint();return;
    }
    if(p.y<gy||p.y>=gy+9*dy)return;
    int j=(p.y-gy)/dy;
    if((p.y-gy)%dy>=ph)return;
    if(p.x>=30&&p.x<121){select(j);repaint();return;}
    if(p.x>=126&&p.x<153){m.put(id(j,5),1-m.read(j,5));return;}
    if(p.x>=158&&p.x<185){m.put(id(j,6),1-m.read(j,6));return;}
    if(p.x<gx||p.x>=gx+16*dx||((p.x-gx)%dx)>=pw||m.read(j,6)||get("freeze")>.5f)return;
    int k=(p.x-gx)/dx,n=page*16+k;
    if(j==8&&(ev.mods.isShiftDown()||ev.mods.isAltDown())){
      m.put("note"+String(n),std::clamp(m.notes[n]->load()+(ev.mods.isShiftDown()?1.f:-1.f),-12.f,24.f));
    }else{int key=7+bank*4+page;m.put(id(j,key),float(int(m.read(j,key))^(1<<k)));}
    repaint();
  }
};
