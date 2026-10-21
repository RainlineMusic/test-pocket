#include "PluginEditor.h"
#include "UserDefaults.h"
#include "DesignerGeometry.h"
namespace {
juce::ColourGradient traceFade(juce::Colour colour){return {colour.withMultipliedAlpha(.08f),50.f,0.f,colour,750.f,0.f,false};}
juce::Font uiFont(float size){return pocketFont(size);}
// Written as raw UTF-8 bytes on purpose: a \u escape in a narrow literal gets
// transcoded to the compiler's execution charset (MSVC without /utf-8 turns it
// into '?'), which is exactly how the dials lost their infinity sign.
constexpr const char* kInfinity="\xe2\x88\x9e";
constexpr const char* kMinusInfinity="-\xe2\x88\x9e";
void text(juce::Graphics& g,const juce::String& s,juce::Rectangle<float> r,float size,juce::Colour c,int align=juce::Justification::centredLeft,float glow=0.f){
    g.setFont(uiFont(juce::jmax(13.2f,size)));
    if(glow>0.f){g.setColour(c.withAlpha(glow));const float o[8][2]={{-1,0},{1,0},{0,-1},{0,1},{-1,-1},{1,1},{-1,1},{1,-1}};for(auto& d:o)g.drawText(s,r.translated(d[0],d[1]),align);}
    g.setColour(c);g.drawText(s,r,align);
}
void stroke(juce::Graphics& g,const juce::Path& p,juce::Colour c,float width){g.setColour(c);g.strokePath(p,juce::PathStrokeType(width,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));}
juce::String hz(double v){return v>=1000?juce::String(v/1000,1)+" kHz":juce::String(juce::roundToInt(v))+" Hz";}
juce::String timeLabel(double seconds){const int ms=juce::roundToInt(seconds*1000);return ms<1000?juce::String(ms)+" ms":juce::String(seconds,seconds==std::floor(seconds)?0:2)+" s";}
constexpr std::array<double,6> windows{{.1,.25,.5,1.,2.,5.}};
juce::Path smoothPath(const std::vector<juce::Point<float>>& points){
    juce::Path p;if(points.empty())return p;p.startNewSubPath(points.front());
    for(size_t i=1;i+1<points.size();++i){auto mid=(points[i]+points[i+1])*.5f;p.quadraticTo(points[i],mid);}
    if(points.size()>1){p.lineTo(points.back());}
    return p;
}
}
juce::Colour PocketLook::pick(juce::uint32 neon,juce::uint32 dark,juce::uint32 white) const {
    juce::ignoreUnused(neon,white);return juce::Colour(dark);
}
juce::Colour PocketLook::ink() const{return tokens().ink;}
juce::Colour PocketLook::muted() const{return tokens().muted;}
juce::Colour PocketLook::accent() const{return tokens().out;}
juce::Colour PocketLook::accent2() const{return tokens().out;}
juce::Colour PocketLook::themedAccent(juce::uint32 colour) const {return juce::Colour(colour);}
juce::Font PocketLook::getTextButtonFont(juce::TextButton&,int){return uiFont(15);}
void PocketLook::drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down){
    if(bool(button.getProperties().getWithDefault("pocket.activationText",false))){
        const float scale=float(button.getProperties().getWithDefault("pocket.activationScale",1.5f));
        const auto r=button.getLocalBounds().toFloat().reduced(.5f*scale);
        if(bool(button.getProperties().getWithDefault("pocket.activationTab",false))){
            if(hover||down){g.setColour(juce::Colours::white.withAlpha(down?.06f:.035f));g.fillRoundedRectangle(r,4*scale);}
            return;
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1d1e21),0.f,r.getY(),
            juce::Colour(0xff0e1010),0.f,r.getY()+3.4f*scale,false));
        g.fillRoundedRectangle(r,4*scale);
        if(hover||down){g.setColour(juce::Colours::white.withAlpha(down?.07f:.035f));g.fillRoundedRectangle(r,4*scale);}
        g.setColour(tokens().neutral.withAlpha(button.hasKeyboardFocus(true)?.65f:.14f));
        g.drawRoundedRectangle(r,4*scale,.65f*scale);return;
    }
    const auto name=button.getButtonText();if(name=="expand"||name=="settings"||name=="power"||name=="freeze"||name=="listen")return;
    const auto t=tokens();auto r=button.getLocalBounds().toFloat().reduced(3);
    g.setColour((hover||down||button.getToggleState())?t.neutral.withAlpha(.15f):t.glass.withAlpha(.8f));g.fillEllipse(r);
    g.setColour(t.neutral);g.drawEllipse(r,.8f);

}
void PocketLook::drawButtonText(juce::Graphics& g,juce::TextButton& b,bool hover,bool down){
    if(bool(b.getProperties().getWithDefault("pocket.activationText",false))){
        const float scale=float(b.getProperties().getWithDefault("pocket.activationScale",1.5f));
        const bool tab=bool(b.getProperties().getWithDefault("pocket.activationTab",false));
        g.setColour((tab?(b.getToggleState()?tokens().out:juce::Colour(0xff8f949c)):tokens().neutral).withAlpha(b.isEnabled()?1.f:.4f));
        if(bool(b.getProperties().getWithDefault("pocket.activationClose",false))){
            const auto centre=b.getLocalBounds().toFloat().getCentre();const float d=4.5f*scale;
            g.drawLine(centre.x-d,centre.y-d,centre.x+d,centre.y+d,1.f*scale);
            g.drawLine(centre.x-d,centre.y+d,centre.x+d,centre.y-d,1.f*scale);return;
        }
        g.setFont(uiFont((tab?11.f:12.f)*scale));
        g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(juce::roundToInt(4*scale)),juce::Justification::centred,1);return;
    }
    auto r=b.getLocalBounds().toFloat();auto name=b.getButtonText();

    if(name=="settings"||name=="power"||name=="freeze"||name=="listen"){
        const size_t index=name=="settings"?0u:(name=="power"?1u:(name=="freeze"?2u:3u));
        const auto icon=index==0?pocket::designer::Icon::settings:(index==1?pocket::designer::Icon::bypass:(index==2?pocket::designer::Icon::freeze:pocket::designer::Icon::listen));
        const auto palette=tokens();const auto tint=palette.brand.withAlpha(b.isEnabled()?1.f:.4f);
        const float scale=juce::jlimit(.75f,4.f,g.getInternalContext().getPhysicalPixelScaleFactor());
        const int width=juce::jmax(1,juce::roundToInt(b.getWidth()*scale)),height=juce::jmax(1,juce::roundToInt(b.getHeight()*scale));
        const bool active=hover||down||b.getToggleState();auto& cache=buttonIcons[index];
        if(!cache.image.isValid()||cache.image.getWidth()!=width||cache.image.getHeight()!=height||cache.tint!=tint||std::abs(cache.scale-scale)>.001f||cache.active!=active){
            cache.image=juce::Image(juce::Image::ARGB,width,height,true,juce::SoftwareImageType());
            cache.tint=tint;cache.scale=scale;cache.active=active;++cache.builds;
            juce::Graphics cg(cache.image);cg.addTransform(juce::AffineTransform::scale(scale));
            const auto bounds=b.getLocalBounds().toFloat();
            if(index>=2){
                const auto circle=bounds.reduced(3.f);
                cg.setColour(active?palette.neutral.withAlpha(.15f):palette.glass.withAlpha(.8f));cg.fillEllipse(circle);
                cg.setColour(palette.brand);cg.drawEllipse(circle,.7f);
            }
            pocket::designer::drawIcon(cg,icon,bounds,tint);
        }
        // Rasterize once in a fixed local coordinate system. CoreGraphics
        // stroke antialiasing must not depend on the editor's current height.
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(cache.image,b.getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);return;
    }
    const auto controlInk=isDark()?tokens().out:ink();
    auto c=r.getCentre();float s=juce::jmin(r.getWidth(),r.getHeight())/40;juce::Path p;
    if(name=="expand"){
        const float unit=float(b.getWidth())/160.f;
        const float direction=b.getToggleState()?-1.f:1.f;
        p.startNewSubPath(c.x-10*unit,c.y-3*unit*direction);p.lineTo(c.x,c.y+3*unit*direction);p.lineTo(c.x+10*unit,c.y-3*unit*direction);
        stroke(g,p,juce::Colours::white,2.f*unit);return;
    }
    if(name=="power"){p.addCentredArc(0,1,8,8,0,.65f,juce::MathConstants<float>::twoPi-.65f,true);p.startNewSubPath(0,-10);p.lineTo(0,-1);p.applyTransform(juce::AffineTransform::scale(s).translated(c.x,c.y));stroke(g,p,controlInk,1.7f*s);return;}

    if(name=="listen"){
        p.addCentredArc(0,0,10,11,0,-juce::MathConstants<float>::halfPi,juce::MathConstants<float>::halfPi,true);
        p.addRoundedRectangle(-11,-1,5,11,2);p.addRoundedRectangle(6,-1,5,11,2);
        p.applyTransform(juce::AffineTransform::scale(s).translated(c.x,c.y));
        stroke(g,p,b.getToggleState()?accent():controlInk,1.7f*s);return;
    }
    if(name=="freeze"){
        // small snowflake: three crossed arms with barbs, lit up while frozen
        for(int arm=0;arm<3;++arm){
            const float a=juce::MathConstants<float>::halfPi+float(arm)*juce::MathConstants<float>::pi/3.f;
            const float dx=std::cos(a),dy=std::sin(a);
            p.startNewSubPath(-dx*10,-dy*10);p.lineTo(dx*10,dy*10);
            for(float sign:{-1.f,1.f})for(float at:{5.5f,9.f}){
                const float bx=dx*at*sign,by=dy*at*sign;
                for(float spread:{.62f,-.62f}){
                    const float ax=std::cos(a+spread),ay=std::sin(a+spread);
                    p.startNewSubPath(bx,by);p.lineTo(bx+ax*3.2f*sign,by+ay*3.2f*sign);
                }
            }
        }
        p.applyTransform(juce::AffineTransform::scale(s).translated(c.x,c.y));
        stroke(g,p,(b.getToggleState()?accent():controlInk).withAlpha(b.isEnabled()?1.f:.35f),1.35f*s);return;
    }
    constexpr int teeth=10;for(int i=0;i<teeth*4;++i){float a=float(i)*juce::MathConstants<float>::twoPi/float(teeth*4)-juce::MathConstants<float>::halfPi;float radius=(i%4==1||i%4==2)?10.f:7.7f;auto pt=juce::Point<float>(std::cos(a)*radius,std::sin(a)*radius);if(i==0)p.startNewSubPath(pt);else p.lineTo(pt);}p.closeSubPath();p.applyTransform(juce::AffineTransform::scale(s).translated(c.x,c.y));stroke(g,p,controlInk,1.65f*s);g.setColour(controlInk);g.drawEllipse(c.x-3.2f*s,c.y-3.2f*s,6.4f*s,6.4f*s,1.65f*s);
}
void PocketLook::drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float minPos,float maxPos,juce::Slider::SliderStyle style,juce::Slider& slider){
    juce::ignoreUnused(slider);
    const float scale=float(slider.getWidth())/670.f;
    const float cy=float(y)+float(h)*.5f;
    const float left=style==juce::Slider::TwoValueHorizontal?minPos:float(x);
    const float right=style==juce::Slider::TwoValueHorizontal?maxPos:pos;
    g.setColour(juce::Colour(0xff161719));g.fillRoundedRectangle(float(x),cy-2*scale,float(w),4*scale,2*scale);
    g.setColour(juce::Colours::black.withAlpha(.5f));g.drawLine(float(x)+scale,cy-2*scale,float(x+w)-scale,cy-2*scale,.6f*scale);
    static const auto band=juce::ImageFileFormat::loadFrom(BinaryData::Frame19Range_png,BinaryData::Frame19Range_pngSize);
    static const auto handle=juce::ImageFileFormat::loadFrom(BinaryData::Frame19Thumb_png,BinaryData::Frame19Thumb_pngSize);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setColour(juce::Colours::white);
    if(right>left)g.drawImage(band,{left,cy-12*scale,right-left,24*scale},juce::RectanglePlacement::stretchToFit);
    auto thumb=[&](float px){g.drawImage(handle,{px-12*scale,cy-12*scale,24*scale,26*scale},juce::RectanglePlacement::stretchToFit);};
    if(style==juce::Slider::TwoValueHorizontal){thumb(minPos);thumb(maxPos);}else thumb(pos);
}

ModernDial::ModernDial(PocketLook& l,juce::String t,juce::String sub,juce::String u,juce::uint32 a,bool inf,bool infMin,bool compactDial,juce::String infLabel):look(l),title(t),subtitle(sub),unit(u),infinity(inf),compact(compactDial){juce::ignoreUnused(a,infMin,infLabel);setSliderStyle(juce::Slider::RotaryVerticalDrag);setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);setName(t);setWantsKeyboardFocus(true);}
void ModernDial::paint(juce::Graphics& g){
    const auto t=look.tokens();const float designWidth=compact?132.f:240.f;
    const float factor=float(getWidth())/designWidth;
    const float scale=g.getInternalContext().getPhysicalPixelScaleFactor();
    const int pw=juce::jmax(1,juce::roundToInt(getWidth()*scale)),ph=juce::jmax(1,juce::roundToInt(getHeight()*scale));
    const juce::Point<float> centre=compact?juce::Point<float>{66.26f,75.40f}:juce::Point<float>{119.269f,122.265f};
    const float radius=compact?51.236f:98.5f,faceRadius=compact?31.34f:60.f;
    if(!materialInChrome&&(!body.isValid()||body.getWidth()!=pw||body.getHeight()!=ph||bodyTheme!=look.theme||std::abs(bodyScale-scale)>.001f)){
        body=juce::Image(juce::Image::ARGB,pw,ph,true,juce::SoftwareImageType());bodyTheme=look.theme;bodyScale=scale;
        ringValue=std::numeric_limits<double>::quiet_NaN();juce::Graphics bg(body);bg.addTransform(juce::AffineTransform::scale(scale*factor));
        pocket::designer::knob(bg,compact,centre,radius,faceRadius);
        pocket::designer::rivets(bg,compact);
        bg.setColour(t.ink);bg.setFont(pocketFont(compact?12.f:16.f));
        bg.drawText(title.toUpperCase(),juce::Rectangle<float>{0,compact?132.f:237.f,designWidth,compact?18.f:26.f},juce::Justification::centred);

    }
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);if(!materialInChrome)g.drawImageTransformed(body,juce::AffineTransform::scale(1.f/bodyScale));
    // Cache the blurred ring independently; audio-driven metering never rebuilds it.
    const float proportion=float(valueToProportionOfLength(getValue()))*(title=="Influence"?.875f:1.f);
    if(!ringImage.isValid()||ringValue!=double(proportion)||ringImage.getWidth()!=pw||ringImage.getHeight()!=ph){
        ringValue=double(proportion);ringImage=juce::Image(juce::Image::ARGB,pw,ph,true,juce::SoftwareImageType());juce::Graphics rg(ringImage);rg.addTransform(juce::AffineTransform::scale(scale*factor));
        const float start=juce::MathConstants<float>::pi,end=start+juce::MathConstants<float>::twoPi*proportion;
        const auto colour=juce::Colours::white;
        juce::Path arc;
        if(proportion>=.99999f)arc.addEllipse(centre.x-radius,centre.y-radius,2*radius,2*radius);
        else if(proportion>0)arc.addCentredArc(centre.x,centre.y,radius,radius,0,start,end,true);
        // Rasterised once per value/size/theme, no idle glow animation.
        if(!arc.isEmpty()){
            juce::Path outline;juce::PathStrokeType(compact?2.f:5.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded).createStrokedPath(outline,arc);
            juce::DropShadow(juce::Colour(0xffced6e2).withAlpha(.6f),8,{0,0}).drawForPath(rg,outline);
            juce::DropShadow(juce::Colour(0xffccd4e0).withAlpha(.8f),3,{0,0}).drawForPath(rg,outline);
            stroke(rg,arc,colour,compact?2.f:3.f);
        }
        const float outer=faceRadius+(compact?13.5f:30.5f),inner=outer-(compact?8.8f:16.9f);
        rg.setColour(juce::Colour(0xffd9d9d9));rg.drawLine(centre.x+inner*std::sin(end),centre.y-inner*std::cos(end),centre.x+outer*std::sin(end),centre.y-outer*std::cos(end),compact?.52f:1.f);
    }
    g.drawImageTransformed(ringImage,juce::AffineTransform::scale(1.f/scale));
    if(emphasis>.001f){juce::Graphics::ScopedSaveState save(g);g.addTransform(juce::AffineTransform::scale(factor));g.setColour(t.ink.withAlpha(emphasis*.10f));g.drawEllipse(centre.x-faceRadius,centre.y-faceRadius,2*faceRadius,2*faceRadius,1.f);}
    const auto value=displayedValue();
    const auto detail=unit=="balance"?balanceLabel():(unit=="dB"?juce::String("dB"):(title=="Duration"?juce::String("Sidechain\nlength"):subtitle));
    const auto key=value+"\n"+detail;
    if(!valueImage.isValid()||valueImage.getWidth()!=pw||valueImage.getHeight()!=ph||valueImageKey!=key||std::abs(valueImageScale-scale)>.001f){
        valueImage=juce::Image(juce::Image::ARGB,pw,ph,true,juce::SoftwareImageType());valueImageKey=key;valueImageScale=scale;
        juce::Graphics vg(valueImage);vg.addTransform(juce::AffineTransform::scale(scale*factor));
        // Inter's JUCE line height differs from Figma's em size; these heights
        // match the measured visible glyph bounds in the supplied PNG.
        vg.setFont(pocketFont(valueTextHeight(value)/factor));vg.setColour(juce::Colours::white);
        vg.drawText(value,juce::Rectangle<float>{centre.x-faceRadius,centre.y-(compact?13.f:17.5f),2*faceRadius,compact?25.f:35.f},juce::Justification::centred);
        vg.setFont(pocketFont(compact?10.f:11.5f));vg.setColour(t.muted);
        if(title=="Duration")vg.drawFittedText(detail,juce::Rectangle<int>(juce::roundToInt(centre.x-faceRadius),juce::roundToInt(centre.y+15),juce::roundToInt(2*faceRadius),30),juce::Justification::centred,2);
        else vg.drawText(detail,juce::Rectangle<float>{centre.x-faceRadius,centre.y+(compact?8.f:17.f),2*faceRadius,20.f},juce::Justification::centred);
    }
    g.setColour(juce::Colours::white);g.drawImageTransformed(valueImage,juce::AffineTransform::scale(1.f/scale));

}

DuckPocketAudioProcessorEditor::DuckPocketAudioProcessorEditor(DuckPocketAudioProcessor& p):AudioProcessorEditor(&p),audioProcessor(p){
    juce::PropertiesFile::Options o;o.applicationName="DuckPocket";o.filenameSuffix="settings";o.folderName="RainlineMusic";o.osxLibrarySubFolder="Application Support";preferences=std::make_unique<juce::PropertiesFile>(o);
    setTheme(PocketTheme::SolidDark,false);
    gainWindow=pocket::UserDefaults::graphWindow(preferences->getDoubleValue("duckPocket.ui.graphWindow",1.));scopeWindow=gainWindow;
    setLookAndFeel(&look);setOpaque(true);setResizable(true,true);
    for(auto* dial:{&influence,&duration,&attack,&midSide})dial->setMaterialInChrome(true);
    for(auto* c:std::initializer_list<juce::Component*>{&influence,&duration,&attack,&outputGain,&sidechainRange,&processingRange,&midSide,&settingsButton,&bypassButton,&freezeButton,&expandButton,&listenButton})addAndMakeVisible(c);
    influenceAttach=std::make_unique<SliderAttachment>(p.parameters,"amount",influence);durationIsRelative=p.parameters.getRawParameterValue("relativeDuration")->load()>.5f;duration.setDurationMode(durationIsRelative);durationAttach=std::make_unique<SliderAttachment>(p.parameters,durationIsRelative?"durationPercent":"duration",duration);duration.setDoubleClickReturnValue(true,durationIsRelative?100:2000);outputAttach=std::make_unique<SliderAttachment>(p.parameters,"outputGain",outputGain);outputGain.setDoubleClickReturnValue(true,0);mixAttach=std::make_unique<SliderAttachment>(p.parameters,"mix",mix);attack.setDoubleClickReturnValue(true,5);attack.onDragStart=[this]{audioProcessor.parameters.getParameter("legacyAttack")->setValueNotifyingHost(0);attackGesture=true;if(attackAttach)attackAttach->beginGesture();};attack.onDragEnd=[this]{if(attackAttach)attackAttach->endGesture();attackGesture=false;};attack.onValueChange=[this]{if(updatingAttack||!attackAttach)return;audioProcessor.parameters.getParameter("legacyAttack")->setValueNotifyingHost(0);if(attackGesture)attackAttach->setValueAsPartOfGesture(float(attack.getValue()));else attackAttach->setValueAsCompleteGesture(float(attack.getValue()));};syncAttackRange();influence.setDoubleClickReturnValue(true,100);midSide.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);midSide.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);midSide.setDoubleClickReturnValue(true,0);msAttach=std::make_unique<SliderAttachment>(p.parameters,"msBalance",midSide);midSide.onValueChange=[this]{midSide.repaint();};
    bypassButton.setClickingTogglesState(true);bypassAttach=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.parameters,"bypass",bypassButton);settingsButton.onClick=[this]{showSettingsMenu();};
    listenButton.setClickingTogglesState(true);listenButton.onClick=[this]{audioProcessor.listenSidechain.store(listenButton.getToggleState());};
    // One button freezes and resumes both graphs at once.
    freezeButton.setClickingTogglesState(true);
    freezeButton.onClick=[this]{setFrozen(freezeButton.getToggleState());};
    auto setupRange=[](juce::Slider& s){s.setSliderStyle(juce::Slider::TwoValueHorizontal);s.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);s.setRange(20,20000,0.);};setupRange(sidechainRange);setupRange(processingRange);sidechainRange.setName("key");processingRange.setName("out");midSide.setName("neutral");
    lowAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("scLow"),[this](float){syncRange();});highAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("scHigh"),[this](float){syncRange();});lowAttach->sendInitialUpdate();highAttach->sendInitialUpdate();
    sidechainRange.onDragStart=[this]{rangeGesture=true;lowAttach->beginGesture();highAttach->beginGesture();};sidechainRange.onValueChange=[this]{float a=float(sidechainRange.getMinValue()),b=float(sidechainRange.getMaxValue());repaint(scaled(0,717,800,47));if(rangeGesture){lowAttach->setValueAsPartOfGesture(a);highAttach->setValueAsPartOfGesture(b);}else{lowAttach->setValueAsCompleteGesture(a);highAttach->setValueAsCompleteGesture(b);}};sidechainRange.onDragEnd=[this]{lowAttach->endGesture();highAttach->endGesture();rangeGesture=false;syncRange();};sidechainRange.onResetMin=[this]{lowAttach->setValueAsCompleteGesture(20);syncRange();};sidechainRange.onResetMax=[this]{highAttach->setValueAsCompleteGesture(20000);syncRange();};
    processLowAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("processLow"),[this](float){syncProcessingRange();});processHighAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("processHigh"),[this](float){syncProcessingRange();});processLowAttach->sendInitialUpdate();processHighAttach->sendInitialUpdate();
    processingRange.onDragStart=[this]{processRangeGesture=true;processLowAttach->beginGesture();processHighAttach->beginGesture();};processingRange.onValueChange=[this]{float a=float(processingRange.getMinValue()),b=float(processingRange.getMaxValue());repaint(scaled(0,764,800,47));if(processRangeGesture){processLowAttach->setValueAsPartOfGesture(a);processHighAttach->setValueAsPartOfGesture(b);}else{processLowAttach->setValueAsCompleteGesture(a);processHighAttach->setValueAsCompleteGesture(b);}};processingRange.onDragEnd=[this]{processLowAttach->endGesture();processHighAttach->endGesture();processRangeGesture=false;syncProcessingRange();};processingRange.onResetMin=[this]{processLowAttach->setValueAsCompleteGesture(20);syncProcessingRange();};processingRange.onResetMax=[this]{processHighAttach->setValueAsCompleteGesture(20000);syncProcessingRange();};

    filtersExpanded=preferences->getBoolValue("duckPocket.ui.filtersExpanded.v2",false);
    expandButton.setClickingTogglesState(true);expandButton.setToggleState(filtersExpanded,juce::dontSendNotification);expandButton.onClick=[this]{setFiltersExpanded(expandButton.getToggleState());};
    int width=p.editorWidth.load();
    if(width<400||width>1500)width=preferences->getIntValue("duckPocket.ui.compactWidth",615);
    width=juce::jlimit(400,1500,width);
    setResizeLimits(400,juce::roundToInt(designHeight()*.5f),1500,juce::roundToInt(designHeight()*1.875f));getConstrainer()->setFixedAspectRatio(800./designHeight());setSize(width,juce::roundToInt(width*designHeight()/800.f));
    preferences->removeValue("duckPocket.ui.expanded");
    // A fixed column budget bounds path construction inside the host GUI.
#if JUCE_WINDOWS
    pathPoints.reserve(900);pathTop.reserve(902);pathBottom.reserve(902);bucketLo.reserve(900);bucketHi.reserve(900);bucketScratch.reserve(900);
#else
    pathPoints.reserve(1200);pathTop.reserve(1202);pathBottom.reserve(1202);bucketLo.reserve(1200);bucketHi.reserve(1200);bucketScratch.reserve(1200);
#endif
    addChildComponent(activationPanel);
    activationPanel.setOpaque(true);
    for(auto* button:{&activateButton,&onlineButton,&offlineButton,&copyDeviceButton,&chooseLicenseButton,&trialButton,&trialStartButton,&activationCloseButton})button->getProperties().set("pocket.activationText",true);
    for(auto* c:std::initializer_list<juce::Component*>{&activationTitle,&activationMessage,&activationStatus,&licenseInput,&activateButton,&onlineButton,&offlineButton,&deviceCodeInput,&deviceCodeLabel,&copyDeviceButton,&chooseLicenseButton,&trialButton,&trialStartButton,&trialAgreement,&trialAccept,&trialAnd,&trialTerms,&trialPrivacy,&activationCloseButton})activationPanel.addAndMakeVisible(c);
    activationTitle.setFont(pocketFont(19,false,true));activationMessage.setFont(uiFont(12));licenseInput.setFont(uiFont(13));deviceCodeInput.setFont(uiFont(11));deviceCodeLabel.setFont(uiFont(12));
    activationTitle.setText("Duck Pocket",juce::dontSendNotification);activateButton.setButtonText("Activate");
    for(auto* tab:{&onlineButton,&offlineButton,&trialButton})tab->getProperties().set("pocket.activationTab",true);
    activationCloseButton.getProperties().set("pocket.activationClose",true);
    activationCloseButton.setTitle("Close activation");
    activationTitle.setJustificationType(juce::Justification::centred);
    activationMessage.setJustificationType(juce::Justification::centred);
    activationStatus.setJustificationType(juce::Justification::centred);
    licenseInput.setMultiLine(false);licenseInput.setInputRestrictions(64);licenseInput.setTextToShowWhenEmpty("DUCK-7K3M-9X2P-6R8N-4W5T",juce::Colours::grey);
    deviceCodeInput.setMultiLine(true,true);deviceCodeInput.setReadOnly(true);deviceCodeInput.setText(pocket::displayDeviceCode(audioProcessor.licenseDeviceCode()),false);
    for(auto* input:{&licenseInput,&deviceCodeInput}){input->setIndents(8,6);input->setScrollbarsShown(false);}
    deviceCodeLabel.setText("Device code",juce::dontSendNotification);
    onlineButton.onClick=[this]{setActivationMode(false);};offlineButton.onClick=[this]{setActivationMode(true);};
    trialButton.onClick=[this]{setTrialMode();};
    trialAgreement.onClick=[this]{trialStartButton.setEnabled(!audioProcessor.trialBusy()&&!audioProcessor.trialStarted()&&trialAgreement.getToggleState());};
    trialStartButton.onClick=[this]{juce::String error;lastOnlineMessage.clear();if(!audioProcessor.startTrial(trialAgreement.getToggleState(),error))activationStatus.setText(error,juce::dontSendNotification);};
    activationCloseButton.onClick=[this]{activationOverride=false;};
    copyDeviceButton.onClick=[this]{juce::SystemClipboard::copyTextToClipboard(pocket::displayDeviceCode(audioProcessor.licenseDeviceCode()));};
    activateButton.onClick=[this]{juce::String error;lastOnlineMessage.clear();if(audioProcessor.startOnlineActivation(licenseInput.getText(),error))activationStatus.setText("Activating...",juce::dontSendNotification);else activationStatus.setText(error,juce::dontSendNotification);};
    licenseInput.onReturnKey=[this]{if(!audioProcessor.onlineActivationBusy())activateButton.triggerClick();};
    activationPanel.onFile=[this](const juce::File& f){importLicense(f);};
    chooseLicenseButton.onClick=[this]{
        if(licenseChooser)return;
        licenseChooser=std::make_unique<juce::FileChooser>("Select Duck Pocket license",juce::File(),"*.ducklicense;*.key;*.txt");
        juce::Component::SafePointer<DuckPocketAudioProcessorEditor> safe(this);
        licenseChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& chooser){
            if(safe){const auto file=chooser.getResult();if(file.existsAsFile())safe->importLicense(file);safe->licenseChooser.reset();}
        });
    };
    setActivationMode(false);
    addChildComponent(updatePanel);
    updateView=audioProcessor.updateService().addEditor();
    updatePanel.onChoice=[this](pocket::updates::Action choice){
        audioProcessor.updateService().choose(updateView,choice);
        if(choice==pocket::updates::Action::download)juce::URL(pocket::updates::accountUrl).launchInDefaultBrowser();
    };
    activationPanel.setVisible(!audioProcessor.isActivated());resized();
    ready=true;p.editorWidth.store(width);PocketTrace discard;while(p.popTrace(discard)){}p.editorOpen.store(true);frameTick();
    // VBlank-driven rendering: long windows have a 30 fps budget; short
    // windows retain the 60 fps interaction rate.
    vblank=std::make_unique<juce::VBlankAttachment>(this,[this]{
        const double now=juce::Time::getMillisecondCounterHiRes();
        const double minimumGap=gainWindow>=2.?1000./30.:1000./60.;
        if(nextFrameMs>0&&now+.75<nextFrameMs)return;
        nextFrameMs=nextFrameMs>0&&now-nextFrameMs<minimumGap?nextFrameMs+minimumGap:now+minimumGap;
        frameTick();
    });
}
DuckPocketAudioProcessorEditor::~DuckPocketAudioProcessorEditor(){audioProcessor.updateService().closeEditor(updateView);updatePanel.onChoice=nullptr;licenseChooser.reset();vblank.reset();
#if DUCK_ENABLE_OPENGL
    if(glowRenderer){glowRenderer->stop();}
    glowRenderer.reset();
#endif
    audioProcessor.listenSidechain.store(false);if(attackGesture&&attackAttach)attackAttach->endGesture();attackAttach.reset();saveSize();audioProcessor.editorOpen.store(false);if(rangeGesture){lowAttach->endGesture();highAttach->endGesture();}if(processRangeGesture){processLowAttach->endGesture();processHighAttach->endGesture();}setLookAndFeel(nullptr);}
void DuckPocketAudioProcessorEditor::setActivationMode(bool offline){
    trialActivation=false;trialButton.setToggleState(false,juce::dontSendNotification);
    for(auto* c:std::initializer_list<juce::Component*>{&trialAgreement,&trialAccept,&trialAnd,&trialTerms,&trialPrivacy,&trialStartButton})c->setVisible(false);
    activationCloseButton.setVisible(activationOverride&&audioProcessor.isActivated());
    offlineActivation=offline;activationPanel.offline=offline;activationPanel.dragging=false;
    onlineButton.setToggleState(!offline,juce::dontSendNotification);offlineButton.setToggleState(offline,juce::dontSendNotification);
    licenseInput.setVisible(!offline);activateButton.setVisible(!offline);
    for(auto* c:std::initializer_list<juce::Component*>{&deviceCodeInput,&deviceCodeLabel,&copyDeviceButton,&chooseLicenseButton})c->setVisible(offline);
    activationMessage.setText(offline?(audioProcessor.licenseDeviceCode().isEmpty()?"System device ID is unavailable. Contact support.":"Get your file at rainlinemusic.com/account.\nDrop it here or choose a file below."):"Enter the license key from your purchase email.",juce::dontSendNotification);
    activationStatus.setText({},juce::dontSendNotification);
    copyDeviceButton.setEnabled(audioProcessor.licenseDeviceCode().isNotEmpty());lastOnlineMessage.clear();resized();activationPanel.repaint();
}
void DuckPocketAudioProcessorEditor::openActivation(){
    if(audioProcessor.hasPaidLicense())return;
    activationOverride=true;setActivationMode(false);activationPanel.setVisible(true);activationPanel.toFront(false);
}
void DuckPocketAudioProcessorEditor::setTrialMode(){
    if(audioProcessor.hasActiveTrial()){activationOverride=false;activationPanel.setVisible(false);return;}
    if(audioProcessor.trialExpired())return;
    setActivationMode(false);trialActivation=true;
    onlineButton.setToggleState(false,juce::dontSendNotification);offlineButton.setToggleState(false,juce::dontSendNotification);trialButton.setToggleState(true,juce::dontSendNotification);
    licenseInput.setVisible(false);activateButton.setVisible(false);
    for(auto* c:std::initializer_list<juce::Component*>{&trialAgreement,&trialAccept,&trialAnd,&trialTerms,&trialPrivacy,&trialStartButton})c->setVisible(true);
    trialAgreement.setVisible(!audioProcessor.trialStarted());trialAccept.setText(audioProcessor.trialStarted()?"Accepted:":"I accept the",juce::dontSendNotification);
    activationMessage.setText("7 days of full access. Internet is required to start\nand verify your trial at least once every 24 hours.",juce::dontSendNotification);
    trialStartButton.setVisible(trialActivation&&!audioProcessor.trialStarted());
    activationStatus.setText(audioProcessor.trialMessage(),juce::dontSendNotification);lastOnlineMessage.clear();resized();
}

void DuckPocketAudioProcessorEditor::importLicense(const juce::File& file){
    juce::String error;if(audioProcessor.importLicenseFile(file,error))activationPanel.setVisible(false);else activationStatus.setText(error,juce::dontSendNotification);
}
void DuckPocketAudioProcessorEditor::saveSize(){if(!ready||!preferences)return;audioProcessor.editorWidth.store(getWidth());preferences->setValue("duckPocket.ui.compactWidth",getWidth());preferences->saveIfNeeded();resizeStamp=0;}
void DuckPocketAudioProcessorEditor::invalidateChrome(){chromeValid=false;activationBackdropDirty=true;repaint();}
void DuckPocketAudioProcessorEditor::setTheme(PocketTheme t,bool persist){juce::ignoreUnused(t,persist);look.theme=PocketTheme::SolidDark;chromeValid=false;for(auto& layer:softwarePlots)layer.reset();
    const auto tokens=look.tokens();
    // One low-frequency 2-D material: vertical depth and horizontal data age.
    // Rebuilt only with the palette, never for incoming audio or graph frames.
    gainFillTexture=juce::Image(juce::Image::ARGB,701,108,true,juce::SoftwareImageType());
    {juce::Image::BitmapData pixels(gainFillTexture,juce::Image::BitmapData::writeOnly);
        for(int y=0;y<108;++y)for(int x=0;x<701;++x){
            const float alpha=(.08f+.92f*float(x)/700.f)*(1.f-float(y)/107.f)*.85f;
            pixels.setPixelColour(x,y,juce::Colour(0xff333b49).withAlpha(alpha));
        }
    }
    traceFades={traceFade(juce::Colour(0xff333b49).withAlpha(.85f)),traceFade(tokens.out.brighter(.35f)),
                traceFade(tokens.out.brighter(.18f).withAlpha(.65f)),traceFade(tokens.out.brighter(.35f)),
                traceFade(tokens.key.brighter(.18f).withAlpha(.65f)),traceFade(tokens.key.brighter(.35f))};
#if DUCK_ENABLE_OPENGL
    for(auto& phosphor:gpuPhosphor)phosphor.reset();
#endif
    updateActivationColours();activationBackdropDirty=true;
    repaint();for(auto* c:getChildren())c->repaint();if(bypassMix>0)juce::MessageManager::callAsync([safe=juce::Component::SafePointer<DuckPocketAudioProcessorEditor>(this)]{if(safe)safe->captureBlurSnapshot();});}
void DuckPocketAudioProcessorEditor::setHistoryWindow(double seconds){gainWindow=scopeWindow=seconds;pocket::UserDefaults::setGraphWindow(seconds);invalidateChrome();}
// A single snowflake button freezes and resumes both graphs together.
void DuckPocketAudioProcessorEditor::setFrozen(bool frozen){
    triggerStamp=-1;gainFrozen=scopeFrozen=frozen;frozenGain.clear();frozenSummary.clear();
    for(auto& layer:softwarePlots)layer.reset();
#if DUCK_ENABLE_OPENGL
    for(auto& phosphor:gpuPhosphor)phosphor.reset();
#endif
    if(frozen){
        frozenGain.reserve(size_t(filled));
        for(int i=0;i<filled;++i)frozenGain.push_back(history[size_t((cursor-filled+i+historyCapacity)%historyCapacity)]);
        frozenSummary.reserve(size_t(summaryFilled));
        for(int i=0;i<summaryFilled;++i)frozenSummary.push_back(summaryHistory[size_t((summaryCursor-summaryFilled+i+summaryCapacity)%summaryCapacity)]);
    }else{
        const double resume=filled?history[size_t((cursor+historyCapacity-1)%historyCapacity)].time:0.;
        gainResume=scopeResume=resume;
    }
    freezeButton.setToggleState(frozen,juce::dontSendNotification);freezeButton.repaint();
    repaint(gainArea);repaint(scopeArea);
}
void DuckPocketAudioProcessorEditor::showSettingsMenu(){juce::PopupMenu root,window;if(audioProcessor.hasActiveTrial()){root.addItem(9900,"Activate");root.addSeparator();}for(size_t i=0;i<windows.size();++i)window.addItem(int(i)+1,timeLabel(windows[i]),true,std::abs(gainWindow-windows[i])<1e-6);root.addSubMenu("Graph window",window);

#if JUCE_WINDOWS
juce::StringArray rendererNames;
if(auto* peer=getPeer()){
    rendererNames=peer->getAvailableRenderingEngines();
    juce::PopupMenu renderers;
    for(int i=0;i<rendererNames.size();++i)
        renderers.addItem(500+i,rendererNames[i],true,i==peer->getCurrentRenderingEngine());
    root.addSeparator();root.addSubMenu("Windows renderer",renderers);
}
#else
juce::StringArray rendererNames;
#endif
#if DUCK_ENABLE_OPENGL && ! JUCE_WINDOWS
root.addSeparator();root.addItem(401,"OpenGL (experimental)",true,glowRenderer!=nullptr);
#endif
juce::PopupMenu latency;const int horizons[]{1,5,10,25};for(int i=0;i<4;++i)latency.addItem(600+i,juce::String(horizons[i])+" ms"+(i==0?" (low latency)":""),true,audioProcessor.getLookaheadMs()==horizons[i]);root.addSeparator();root.addSubMenu("Lookahead",latency);root.addSeparator();root.addItem(301,"Percentage Duration",true,durationIsRelative);root.addItem(302,"Sidechain normalization",true,audioProcessor.parameters.getRawParameterValue("scNormalize")->load()>.5f);root.addSeparator();root.addItem(juce::PopupMenu::Item(juce::String("Duck Pocket ")+JucePlugin_VersionString).setEnabled(false).setColour(look.muted()));auto safe=juce::Component::SafePointer<DuckPocketAudioProcessorEditor>(this);root.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(settingsButton),[safe,rendererNames](int id){if(!safe||id==0)return;if(id==9900){safe->openActivation();return;}
#if JUCE_WINDOWS
if(id>=500&&id<500+rendererNames.size()){safe->setWindowsRenderer(rendererNames[id-500],true);return;}
#endif
#if DUCK_ENABLE_OPENGL && ! JUCE_WINDOWS
if(id==401){safe->setOpenGL(safe->glowRenderer==nullptr);return;}
#endif
if(id==302){auto* prm=safe->audioProcessor.parameters.getParameter("scNormalize");prm->beginChangeGesture();prm->setValueNotifyingHost(prm->getValue()>.5f?0.f:1.f);prm->endChangeGesture();return;}if(id>=600&&id<=603){safe->audioProcessor.selectLookahead(id-600);safe->syncAttackRange();return;}if(id>=1&&id<=6)safe->setHistoryWindow(windows[size_t(id-1)]);else if(id==301){safe->audioProcessor.selectDurationMode(!safe->durationIsRelative);safe->syncDurationMode();}});}
void DuckPocketAudioProcessorEditor::syncDurationMode(){
    const bool relative=audioProcessor.parameters.getRawParameterValue("relativeDuration")->load()>.5f;
    if(relative==durationIsRelative)return;
    durationIsRelative=relative;durationAttach.reset();duration.setDurationMode(relative);
    durationAttach=std::make_unique<SliderAttachment>(audioProcessor.parameters,relative?"durationPercent":"duration",duration);
    duration.setDoubleClickReturnValue(true,relative?100:2000);
}
void DuckPocketAudioProcessorEditor::syncAttackRange(){
    const bool extended=audioProcessor.usesExtendedAttack();
    const double maximum=extended?audioProcessor.getLookaheadMs():juce::jmin(5,audioProcessor.getLookaheadMs());
    attack.setDoubleClickReturnValue(true,juce::jmin(5.,maximum));
    const bool rebind=!attackAttach||extended!=attackUsesMs;
    if(rebind){
        if(attackGesture&&attackAttach){attackAttach->endGesture();attackGesture=false;}
        attackAttach.reset();attackUsesMs=extended;
    }
    if(attack.getMaximum()!=maximum){
        updatingAttack=true;attack.setRange(0.,maximum,.1);
        auto& parameter=audioProcessor.attackParameter();
        attack.setValue(juce::jlimit(0.,maximum,double(parameter.convertFrom0to1(parameter.getValue()))),juce::dontSendNotification);
        updatingAttack=false;attack.repaint();
    }
    if(rebind){
        attackAttach=std::make_unique<juce::ParameterAttachment>(audioProcessor.attackParameter(),[this](float value){
            updatingAttack=true;attack.setValue(juce::jlimit(0.,attack.getMaximum(),double(value)),juce::dontSendNotification);updatingAttack=false;attack.repaint();
        },nullptr);
        attackAttach->sendInitialUpdate();
    }
}
// Read the values straight from the parameters. The raw atomics are updated by a
// separate listener that can run *after* this attachment callback, so when a host
// changes both ends at once (factory default, preset load) one end was stale.
static float paramValue(juce::AudioProcessorValueTreeState& apvts,const char* id){auto* prm=apvts.getParameter(id);return prm->convertFrom0to1(prm->getValue());}
void DuckPocketAudioProcessorEditor::syncRange(){if(rangeGesture)return;float a=paramValue(audioProcessor.parameters,"scLow"),b=paramValue(audioProcessor.parameters,"scHigh");sidechainRange.setMinAndMaxValues(juce::jmin(a,b),juce::jmax(a,b),juce::dontSendNotification);repaint(scaled(0,717,800,47));}
void DuckPocketAudioProcessorEditor::syncProcessingRange(){if(processRangeGesture)return;float a=paramValue(audioProcessor.parameters,"processLow"),b=paramValue(audioProcessor.parameters,"processHigh");processingRange.setMinAndMaxValues(juce::jmin(a,b),juce::jmax(a,b),juce::dontSendNotification);repaint(scaled(0,764,800,47));}
juce::Rectangle<int> DuckPocketAudioProcessorEditor::scaled(float x,float y,float w,float h) const {float s=float(getWidth())/800;return{juce::roundToInt(x*s),juce::roundToInt(y*s),juce::roundToInt(w*s),juce::roundToInt(h*s)};}
void DuckPocketAudioProcessorEditor::mouseDoubleClick(const juce::MouseEvent& event){
    if(scaled(11,5,112,43).contains(event.getPosition()))audioProcessor.playDuck();
}
void DuckPocketAudioProcessorEditor::resized(){
    freezeButton.setBounds(scaled(327,322,22,22));listenButton.setBounds(scaled(351,322,22,22));
    settingsButton.setBounds(scaled(715,7,32,32));bypassButton.setBounds(scaled(754,7,32,32));
    // Header buttons end at Y=39; preserve the full Y=42 rivet without
    // extending the transparent dial hit region into Settings at small sizes.
    influence.setBounds(scaled(60,40,240,268));duration.setBounds(scaled(503,40,240,268));
    attack.setBounds(scaled(334,3,132,150));midSide.setBounds(scaled(334,154,132,150));
    mix.setBounds(0,0,0,0);outputGain.setBounds(scaled(378,325,90,16));
    expandButton.setBounds(scaled(320,686,160,34));listenButton.setVisible(true);
    activationPanel.setBounds(getLocalBounds());
    updatePanel.setBounds(getLocalBounds());
    // SVG card: 325 units wide, 10-unit insets, 27-unit controls.
    // Extra vertical room retains the existing title and a separate status line.
    const float baseHeight=trialActivation?(audioProcessor.trialStarted()?215.f:247.f):(offlineActivation?263.f:207.f);
    const float scale=juce::jmin(1.5f,float(getWidth()-24)/325.f,float(getHeight()-24)/baseHeight);
    activationPanel.uiScale=scale;
    const int cardWidth=juce::roundToInt(325*scale),cardHeight=juce::roundToInt(baseHeight*scale);
    activationPanel.card=juce::Rectangle<int>(cardWidth,cardHeight).withCentre(getLocalBounds().getCentre());
    activationPanel.palette=look.tokens();
    const auto card=activationPanel.card;
    auto bounds=[&](float x,float y,float w,float height){return (juce::Rectangle<float>(x,y,w,height)*scale).toNearestInt().translated(card.getX(),card.getY());};
    activationTitle.setBounds(bounds(42,10,241,24));
    activationCloseButton.setBounds(bounds(288,9,27,27));
    // One segmented well, instead of three unrelated outlined buttons.
    onlineButton.setBounds(bounds(10,43,101,27));offlineButton.setBounds(bounds(112,43,101,27));trialButton.setBounds(bounds(214,43,101,27));
    activationMessage.setBounds(bounds(10,82,305,36));
    activationStatus.setBounds(bounds(10,119,305,trialActivation?47:32));
    trialAgreement.setBounds(bounds(10,177,20,22));trialAccept.setBounds(bounds(34,177,63,22));
    trialTerms.setBounds(bounds(97,177,59,22));trialAnd.setBounds(bounds(158,177,25,22));trialPrivacy.setBounds(bounds(183,177,86,22));
    trialStartButton.setBounds(bounds(10,210,305,27));
    const auto agreementFont=uiFont(11*scale);auto linkFont=agreementFont;linkFont.setUnderline(true);
    for(auto* label:{&trialAccept,&trialAnd}){label->setFont(agreementFont);label->setBorderSize(juce::BorderSize<int>(0));label->setJustificationType(juce::Justification::centredLeft);}
    trialTerms.setFont(linkFont,false,juce::Justification::centredLeft);trialPrivacy.setFont(linkFont,false,juce::Justification::centredLeft);
    licenseInput.setBounds(bounds(10,170,214,27));activateButton.setBounds(bounds(231,170,84,27));
    deviceCodeLabel.setBounds(bounds(10,163,305,18));deviceCodeInput.setBounds(bounds(10,185,305,28));
    copyDeviceButton.setBounds(bounds(10,226,150,27));chooseLicenseButton.setBounds(bounds(166,226,149,27));
    activationTitle.setFont(pocketFont(16*scale,false,true));activationMessage.setFont(uiFont(12*scale));
    activationStatus.setFont(uiFont(11*scale));deviceCodeLabel.setFont(uiFont(11*scale));
    for(auto* label:{&activationTitle,&activationMessage,&activationStatus,&deviceCodeLabel})label->setBorderSize(juce::BorderSize<int>(0));
    licenseInput.setFont(uiFont(12*scale));deviceCodeInput.setFont(uiFont(10*scale));
    for(auto* input:{&licenseInput,&deviceCodeInput})input->setIndents(juce::roundToInt(7*scale),juce::roundToInt(5*scale));
    for(auto* button:{&activateButton,&onlineButton,&offlineButton,&copyDeviceButton,&chooseLicenseButton,&trialButton,&trialStartButton,&activationCloseButton})button->getProperties().set("pocket.activationScale",scale);
    updateActivationColours();
    activationBackdropDirty=true;
    activationPanel.toFront(false);
    if(updatePanel.isVisible()&&!activationPanel.isVisible())updatePanel.toFront(false);
    sidechainRange.setVisible(filtersExpanded);processingRange.setVisible(filtersExpanded);
    sidechainRange.setBounds(scaled(65,735,670,28));processingRange.setBounds(scaled(65,782,670,28));
    blurArea=getLocalBounds();gainArea=scaled(32,339,752,160);scopeArea=scaled(32,526,752,160);
    blurredSnapshot={};if(ready){
        audioProcessor.editorWidth.store(getWidth());
        // Height-only folds need no cache debounce. Real width changes still
        // invalidate chrome so the idle VBlank tick completes the delayed rebuild.
        if(chrome.isValid()&&chrome.getWidth()!=juce::roundToInt(getWidth()*chromeScale)){
            chromeValid=false;resizeStamp=juce::Time::getMillisecondCounterHiRes();
        }
    }
}
void DuckPocketAudioProcessorEditor::setFiltersExpanded(bool expanded,bool persist){
    if(filtersExpanded==expanded)return;
    if(!expanded){audioProcessor.listenSidechain.store(false);listenButton.setToggleState(false,juce::dontSendNotification);}
    filtersExpanded=expanded;expandButton.setToggleState(expanded,juce::dontSendNotification);
    if(persist&&preferences)preferences->setValue("duckPocket.ui.filtersExpanded.v2",expanded);
    // Do not constrain the old collapsed bounds against the new minimum height:
    // setResizeLimits would transiently change the width before setSize (especially
    // at 400px), rebuilding both dials/plots. Install limits, then resize once.
    const int width=getWidth();auto* limits=getConstrainer();
    limits->setSizeLimits(400,juce::roundToInt(designHeight()*.5f),1500,juce::roundToInt(designHeight()*1.875f));
    limits->setFixedAspectRatio(800./designHeight());
    setSize(width,juce::roundToInt(width*designHeight()/800.f));repaint();
}
void DuckPocketAudioProcessorEditor::panel(juce::Graphics& g,juce::Rectangle<float> r){
    const auto t=look.tokens();juce::Path shadow;shadow.addRoundedRectangle(r,10);juce::DropShadow(juce::Colours::black.withAlpha(.20f),5,{0,2}).drawForPath(g,shadow);
    g.setGradientFill(juce::ColourGradient(t.raised.brighter(.035f),r.getX(),r.getY(),t.raised.darker(.035f),r.getRight(),r.getBottom(),false));g.fillRoundedRectangle(r,10);
    g.setColour(t.border);g.drawRoundedRectangle(r,10,.8f);g.setColour(look.isDark()?juce::Colours::white.withAlpha(.055f):juce::Colours::white.withAlpha(.45f));g.drawLine(r.getX()+10,r.getY()+.5f,r.getRight()-10,r.getY()+.5f,.8f);
}
/*
    Only the moving traces are painted here. Everything static (panels, grids,
    labels, gradients and their glow passes) lives in the cached chrome image, so
    a timer tick no longer re-rasterises the whole window. That was the real cost
    of running several open editors in one host: each one repainted every pixel,
    with glow, 60 times a second on the shared message thread.
*/
void DuckPocketAudioProcessorEditor::graph(juce::Graphics& g,juce::Rectangle<float> box,bool gain){
    const juce::Rectangle<float> plot(box.getX()+18,box.getY()+27,box.getWidth()-52,box.getHeight()-53);
    const bool frozen=gain?gainFrozen:scopeFrozen;
    // The two-millisecond rollup preserves min/max peaks while reducing the
    // five-second scan from ~12k records to ~2.5k records per graph.
    const bool longWindow=(gain?gainWindow:scopeWindow)>=2.;
    const auto& snap=longWindow?frozenSummary:frozenGain;
    const int count=frozen?int(snap.size()):(longWindow?summaryFilled:filled);
    if(count<2)return;
    auto at=[&](int i)->const PocketTrace& {return frozen?snap[size_t(i)]:(longWindow?summaryHistory[size_t((summaryCursor-count+i+summaryCapacity)%summaryCapacity)]:history[size_t((cursor-count+i+historyCapacity)%historyCapacity)]);};
    const double window=gain?gainWindow:scopeWindow,resume=gain?gainResume:scopeResume;
    // Smoothed display clock (see frameTick) instead of "time of the newest packet",
    // which advances in audio-block sized steps and made the whole graph stutter.
    const double now=(frozen||displayTime<=0.)?at(count-1).time:displayTime;
    juce::Graphics::ScopedSaveState clip(g);g.reduceClipRegion(plot.toNearestInt());
    // Column count must track *physical* pixels, not the fixed 800-wide design
    // rect. `g` already carries the editor's own upscale transform (paint()
    // applies getWidth()/800 before calling us) plus the OS/Retina device
    // scale, so getPhysicalPixelScaleFactor() gives the true logical-to-device
    // ratio in one number. Without this the trace was always built from ~600
    // points (the design width) and then stretched to however big the window
    // or display scale actually was, which is what made it look chunky/low-res
    // once resized above ~800px or viewed on a HiDPI screen.
    const float physicalScale=juce::jlimit(1.f,8.f,g.getInternalContext().getPhysicalPixelScaleFactor());
    // Windows uses the host CPU Graphics path for the live plots. Rasterising
    // every physical pixel made a 150-200% desktop render needlessly expensive
    // and three editors could saturate Ableton's shared message thread. A
    // logical-resolution raster keeps the trace crisp while retaining 60 Hz
    // VBlank updates; the host scales the logical path to the final window.
#if JUCE_WINDOWS
    constexpr float graphOversample=1.f;
    constexpr int maxGraphColumns=800;
#else
    constexpr float graphOversample=8.f;
    constexpr int maxGraphColumns=1200;
#endif
    const int columns=juce::jlimit(2,maxGraphColumns,
                                   juce::roundToInt(plot.getWidth()*juce::jmin(physicalScale,graphOversample)));
    const float span=plot.getWidth()/float(columns-1);
    // Buckets are locked to absolute time, so every bucket always holds the same
    // samples while it scrolls; the fractional part of "now" shifts them by sub-pixel
    // amounts. Previously the bucket edges moved with "now", so min/max values of a
    // column changed from frame to frame (worst at long windows, where one column
    // covers dozens of packets) and the graph shimmered.
    const double bucketSeconds=window/double(columns-1);
    const long long newestIdx=static_cast<long long>(std::floor(now/bucketSeconds));
    const float frac=float(now/bucketSeconds-double(newestIdx));
    auto xOf=[&](int c){return plot.getX()+(float(c)+.5f-frac)*span;};
    auto bucketAge=[&](double t){return newestIdx-static_cast<long long>(std::floor(t/bucketSeconds));};

    // Fill holes between real trace buckets. At the 100 ms view there are fewer
    // audio packets than physical pixels; interpolation prevents long stair-step
    // diagonals without inventing peaks (the real bucket extrema remain anchors).
    auto interpolate=[&](bool pair){
        int previous=-1;
        for(int c=0;c<columns;++c){
            const bool valid=pair?bucketHi[size_t(c)]>=bucketLo[size_t(c)]:bucketLo[size_t(c)]<=1.f;
            if(!valid)continue;
            if(previous>=0&&c>previous+1){
                const float lo0=bucketLo[size_t(previous)],lo1=bucketLo[size_t(c)];
                const float hi0=pair?bucketHi[size_t(previous)]:0.f,hi1=pair?bucketHi[size_t(c)]:0.f;
                for(int x=previous+1;x<c;++x){const float t=float(x-previous)/float(c-previous);bucketLo[size_t(x)]=lo0+t*(lo1-lo0);if(pair)bucketHi[size_t(x)]=hi0+t*(hi1-hi0);}
            }
            previous=c;
        }
    };

    if(gain){
        bucketLo.assign(size_t(columns),2.f);
        for(int i=count-1;i>=0;--i){const auto& v=at(i);const long long k=bucketAge(v.time);if(k>columns-1)break;if(k<0)continue;if(!frozen&&v.time<resume)continue;if(!std::isfinite(v.gain))continue;const size_t c=size_t(columns-1-int(k));bucketLo[c]=juce::jmin(bucketLo[c],juce::jlimit(0.f,1.f,v.gain));}
        interpolate(false);
        pathPoints.clear();
        for(int c=0;c<columns;++c)if(bucketLo[size_t(c)]<=1.f)pathPoints.push_back({xOf(c),plot.getBottom()-bucketLo[size_t(c)]*plot.getHeight()});
        if(pathPoints.size()>1){
            juce::Path fill;fill.startNewSubPath(pathPoints.front());for(const auto& point:pathPoints)fill.lineTo(point);fill.lineTo(pathPoints.back().x,plot.getY());fill.lineTo(pathPoints.front().x,plot.getY());fill.closeSubPath();
            g.setTiledImageFill(gainFillTexture,50,366,1.f);g.fillPath(fill);
            juce::Path path;path.startNewSubPath(pathPoints.front());for(size_t i=1;i<pathPoints.size();++i)path.lineTo(pathPoints[i]);
            g.setGradientFill(traceFades[1]);g.strokePath(path,juce::PathStrokeType(1.65f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        }
        return;
    }

    for(int kind=1;kind>=0;--kind){
        bucketLo.assign(size_t(columns),1.f);bucketHi.assign(size_t(columns),-1.f);
        bool any=false;
        for(int i=count-1;i>=0;--i){const auto& v=at(i);const long long k=bucketAge(v.time);if(k>columns-1)break;if(k<0)continue;if(!frozen&&v.time<resume)continue;const float lo=kind?v.keyLo:v.outLo,hi=kind?v.keyHi:v.outHi;if(!std::isfinite(lo)||!std::isfinite(hi))continue;const size_t c=size_t(columns-1-int(k));bucketLo[c]=juce::jmin(bucketLo[c],juce::jlimit(-1.f,1.f,lo));bucketHi[c]=juce::jmax(bucketHi[c],juce::jlimit(-1.f,1.f,hi));any=true;}
        if(!any)continue;
        interpolate(true);
        bucketScratch=bucketLo;
        for(int c=1;c+1<columns;++c)if(bucketHi[size_t(c-1)]>=bucketLo[size_t(c-1)]&&bucketHi[size_t(c)]>=bucketLo[size_t(c)]&&bucketHi[size_t(c+1)]>=bucketLo[size_t(c+1)])bucketScratch[size_t(c)]=.25f*bucketLo[size_t(c-1)]+.5f*bucketLo[size_t(c)]+.25f*bucketLo[size_t(c+1)];
        bucketLo.swap(bucketScratch);bucketScratch=bucketHi;
        for(int c=1;c+1<columns;++c)if(bucketHi[size_t(c-1)]>=bucketLo[size_t(c-1)]&&bucketHi[size_t(c)]>=bucketLo[size_t(c)]&&bucketHi[size_t(c+1)]>=bucketLo[size_t(c+1)])bucketScratch[size_t(c)]=.25f*bucketHi[size_t(c-1)]+.5f*bucketHi[size_t(c)]+.25f*bucketHi[size_t(c+1)];
        bucketHi.swap(bucketScratch);pathTop.clear();pathBottom.clear();
        // No centre trace in silence: only columns whose envelope is visibly above
        // the noise floor are drawn. Each audible run becomes its own shape that
        // tapers to the centre line at both ends, so nothing is drawn across gaps.
        constexpr float silenceThreshold=.004f;
        const float midY=plot.getCentreY();
        auto active=[&](int c){const float lo=bucketLo[size_t(c)],hi=bucketHi[size_t(c)];return hi>=lo&&juce::jmax(std::abs(lo),std::abs(hi))>silenceThreshold;};
        juce::Path aggregate;
        for(int c=0;c<columns;){
            if(!active(c)){++c;continue;}
            int e=c;while(e+1<columns&&active(e+1))++e;
            pathTop.clear();pathBottom.clear();
            const float x0=xOf(c-1),x1=xOf(e+1);
            pathTop.push_back({x0,midY});pathBottom.push_back({x0,midY});
            for(int i=c;i<=e;++i){const float x=xOf(i);pathTop.push_back({x,midY-bucketHi[size_t(i)]*plot.getHeight()*.5f});pathBottom.push_back({x,midY-bucketLo[size_t(i)]*plot.getHeight()*.5f});}
            pathTop.push_back({x1,midY});pathBottom.push_back({x1,midY});
            c=e+1;
            // Keep all audible runs in one compound path.  The previous code
            // submitted a fill and a stroke for every run, which became very
            // expensive when the waveform crossed the silence threshold.
            aggregate.startNewSubPath(pathTop.front());
            if(longWindow){for(size_t i=1;i<pathTop.size();++i)aggregate.lineTo(pathTop[i]);}
            else {for(size_t i=1;i+1<pathTop.size();++i)aggregate.quadraticTo(pathTop[i],(pathTop[i]+pathTop[i+1])*.5f);aggregate.lineTo(pathTop.back());}
            aggregate.lineTo(pathBottom.back());
            if(longWindow){for(size_t i=pathBottom.size()-1;i>0;--i)aggregate.lineTo(pathBottom[i-1]);}
            else for(size_t i=pathBottom.size()-1;i>1;--i)aggregate.quadraticTo(pathBottom[i-1],(pathBottom[i-1]+pathBottom[i-2])*.5f);
            aggregate.lineTo(pathBottom.front());aggregate.closeSubPath();
        }
        // Age fade is part of the existing fill/stroke, with no extra pass.
        if(!aggregate.isEmpty()){
            g.setGradientFill(traceFades[kind?4:2]);g.fillPath(aggregate);
            g.setGradientFill(traceFades[kind?5:3]);g.strokePath(aggregate,juce::PathStrokeType(1.1f));
        }
    }
}
void DuckPocketAudioProcessorEditor::paintChrome(juce::Graphics& g){
    const float physicalScale=juce::jlimit(.75f,4.f,g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w=juce::jmax(1,juce::roundToInt(getWidth()*physicalScale)),h=juce::jmax(1,juce::roundToInt(expandedDesignHeight*float(getWidth())/800.f*physicalScale));
    const bool resizing=resizeStamp>0&&juce::Time::getMillisecondCounterHiRes()-resizeStamp<100;
    if((!chromeValid||!chrome.isValid()||chrome.getWidth()!=w||chrome.getHeight()!=h||std::abs(chromeScale-physicalScale)>.001f)&&(!resizing||!chrome.isValid())){
        ++chromeBuildCount;chrome=juce::Image(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());chromeScale=physicalScale;juce::Graphics cg(chrome);cg.addTransform(juce::AffineTransform::scale(physicalScale*float(getWidth())/800.f));const auto t=look.tokens();
        juce::ignoreUnused(t);
        static const auto material=juce::ImageFileFormat::loadFrom(BinaryData::Frame19Material_png,BinaryData::Frame19Material_pngSize);
        cg.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        cg.drawImage(material,{0,0,800.f,expandedDesignHeight},juce::RectanglePlacement::stretchToFit);
        for(int i=0;i<2;++i){const float top=i?553.f:366.f,bottom=top+107.f;
            const auto palette=look.tokens();const double window=i?scopeWindow:gainWindow;
            text(cg,i?"+1":"100%",{755,top-6,44,16},10,palette.ink);
            text(cg,i?"-1":"0%",{755,bottom-7,44,16},10,palette.ink);
            text(cg,"-"+timeLabel(window),{50,bottom+2,120,16},9,palette.muted);
            text(cg,"NOW",{670,bottom+2,80,16},9,palette.muted,juce::Justification::centredRight);
        }
        chromeValid=true;
    }
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
#if DUCK_ENABLE_OPENGL
    juce::Graphics::ScopedSaveState clip(g);
    if(glowRenderer&&glowRenderer->ready.load()&&glowRenderer->presented.load()&&!capturingBlur&&bypassMix<.5f){
        // Component painting overlays OpenGL. Transparent plot apertures expose
        // the GPU-rendered glass/grid/glow; crisp CPU cores remain above it.
        g.excludeClipRegion(scaled(50,366,700,107));g.excludeClipRegion(scaled(50,553,700,107));
    }
#endif
    // Keep one expanded-height chrome cache. Folding clips the bottom; it never
    // stretches the graph bed or regenerates top materials at the same width/DPI.
    // Use the cached image's actual pixel aspect, avoiding an extra fractional
    // Y scale on CoreGraphics when width*826/800 rounds to physical pixels.
    g.fillAll(look.tokens().chassis);
    const juce::Image* background=&chrome;
#if JUCE_WINDOWS
    // JUCE 8.0.4 converts a SoftwareImageType on *every* D2D drawImage call.
    // Keep the native image (and its device texture) for the whole chrome revision.
    // Conversion happens after the software Graphics used to build chrome dies.
    if(auto* peer=getPeer()){
        const auto engines=peer->getAvailableRenderingEngines();
        const int engine=peer->getCurrentRenderingEngine();
        if(juce::isPositiveAndBelow(engine,engines.size())&&engines[engine].containsIgnoreCase("Direct2D")){
            if(!nativeChrome.isValid()||nativeChromeRevision!=chromeBuildCount){
                nativeChrome=juce::NativeImageType().convert(chrome);
                gainFillTexture=juce::NativeImageType().convert(gainFillTexture);
                nativeChromeRevision=chromeBuildCount;++nativeChromeBuildCount;
            }
            if(nativeChrome.isValid())background=&nativeChrome;
        }
    }
#endif
    g.drawImage(*background,{0,0,float(getWidth()),float(chrome.getHeight())*float(getWidth())/float(chrome.getWidth())},juce::RectanglePlacement::stretchToFit);
}

void DuckPocketAudioProcessorEditor::paintDynamicLabels(juce::Graphics& g){
    for(int i=0;i<2;++i){auto& range=i?processingRange:sidechainRange;const float y=i?764.f:717.f;
        text(g,i?"Processing Range":"Sidechain Filter",{240,y,320,22},12,look.ink(),juce::Justification::centred);
        const float valueY=i?784.f:737.f;
        text(g,hz(range.getMinValue()),{3,valueY,47,22},10,look.tokens().out,juce::Justification::centred);
        text(g,hz(range.getMaxValue()),{746,valueY,51,22},10,look.tokens().out,juce::Justification::centred);
    }
}

void DuckPocketAudioProcessorEditor::paint(juce::Graphics& g){
    ++paintCount;paintChrome(g);juce::Graphics::ScopedSaveState save(g);g.addTransform(juce::AffineTransform::scale(float(getWidth())/800));

#if DUCK_ENABLE_OPENGL
    if(glowRenderer&&glowRenderer->ready.load()&&!capturingBlur&&bypassMix<.5f){
        if(g.clipRegionIntersects({50,366,700,107})||g.clipRegionIntersects({50,553,700,107})){
        auto frame=std::make_shared<PocketGlowRenderer::Frame>();frame->width=getWidth();frame->height=getHeight();frame->chromeRevision=chromeBuildCount;frame->time=displayTime;frame->frozen=gainFrozen||scopeFrozen;frame->rasterScale=g.getInternalContext().getPhysicalPixelScaleFactor();
        for(int i=0;i<2;++i){const float y=i?526.f:339.f;const juce::Rectangle<float> plot(50,y+27,700,107);auto& layer=frame->plots[size_t(i)];
            if(!g.clipRegionIntersects(plot.toNearestInt())&&lastGpuFrame&&lastGpuFrame->chromeRevision==frame->chromeRevision){layer=lastGpuFrame->plots[size_t(i)];continue;}
            layer.bounds=scaled(50,y+27,700,107);
            const float device=float(chrome.getWidth())/float(getWidth());auto crop=(layer.bounds.toFloat()*device).toNearestInt().getIntersection(chrome.getBounds());layer.background=chrome.getClippedImage(crop);
            const float coreScale=g.getInternalContext().getPhysicalPixelScaleFactor();
            layer.core=juce::Image(juce::Image::ARGB,juce::jmax(1,juce::roundToInt(plot.getWidth()*coreScale)),juce::jmax(1,juce::roundToInt(plot.getHeight()*coreScale)),true,juce::SoftwareImageType());
            juce::Graphics cg(layer.core);cg.addTransform(juce::AffineTransform::translation(-plot.getX(),-plot.getY()).scaled(coreScale));
            graph(cg,{32,y,752,160},i==0);layer.intensity=0.f;
        }
        lastGpuFrame=frame;glowRenderer->publish(std::move(frame));
        }
    }else
#endif
    {for(int i=0;i<2;++i){const float y=i?526.f:339.f;const juce::Rectangle<float> plot(50,y+27,700,107);if(!g.clipRegionIntersects(plot.toNearestInt()))continue;
        // On Windows use the native Graphics context directly, rather than
        // uploading offscreen cores and compositing a full-DPI bloom on CPU.
        graph(g,{32,y,752,160},i==0);
    }}
    if(triggerStamp>=0&&!gainFrozen){const float flash=1.f-float((juce::Time::getMillisecondCounterHiRes()-triggerStamp)/180.);if(flash>0){g.setColour(look.tokens().out.withAlpha(flash*.45f));g.fillRect(748.f,366.f,2.f,107.f);}}
    if(filtersExpanded&&g.clipRegionIntersects({0,717,800,109}))paintDynamicLabels(g);
}
void DuckPocketAudioProcessorEditor::captureBlurSnapshot(){
    if(capturingBlur||blurArea.isEmpty())return;
    capturingBlur=true;const float old=bypassMix;bypassMix=0;
    const float oldUpdateAlpha=updatePanel.getAlpha();updatePanel.setAlpha(0);
    const float snapshotScale=juce::jlimit(1.f,2.f,chromeScale);
    auto source=createComponentSnapshot(blurArea,true,snapshotScale);
    updatePanel.setAlpha(oldUpdateAlpha);bypassMix=old;capturingBlur=false;
    if(!source.isValid()||source.getWidth()<8||source.getHeight()<8)return;
    const int w=source.getWidth(),h=source.getHeight();
    // JUCE 8.0.4 convolution forms out-of-image edge pointers before checking
    // bounds (UBSan on macOS). Reuse the clamped, premultiplied separable blur.
    juce::Image horizontal(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    juce::Image soft(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    const int radius=juce::jmax(1,juce::roundToInt(float(getWidth())/800.f*3.f*snapshotScale));
    for(int pass=0;pass<3;++pass){PocketSoftwareGlow::boxBlur(pass==0?source:soft,horizontal,true,radius);PocketSoftwareGlow::boxBlur(horizontal,soft,false,radius);}
    blurredSnapshot=soft;
}
void DuckPocketAudioProcessorEditor::updateActivationColours(){
    const auto palette=look.tokens();activationPanel.palette=palette;
    activationTitle.setColour(juce::Label::textColourId,palette.ink);activationMessage.setColour(juce::Label::textColourId,palette.muted);deviceCodeLabel.setColour(juce::Label::textColourId,palette.muted);
    activationStatus.setColour(juce::Label::textColourId,palette.out);
    trialAgreement.setColour(juce::ToggleButton::textColourId,palette.ink);trialAgreement.setColour(juce::ToggleButton::tickColourId,palette.out);trialAgreement.setColour(juce::ToggleButton::tickDisabledColourId,palette.muted);
    for(auto* label:{&trialAccept,&trialAnd})label->setColour(juce::Label::textColourId,palette.ink);
    trialTerms.setColour(juce::HyperlinkButton::textColourId,palette.out);trialPrivacy.setColour(juce::HyperlinkButton::textColourId,palette.out);
    for(auto* input:{&licenseInput,&deviceCodeInput}){
        input->setColour(juce::TextEditor::backgroundColourId,palette.glass);input->setColour(juce::TextEditor::textColourId,palette.ink);
        input->setColour(juce::TextEditor::outlineColourId,palette.border);input->setColour(juce::TextEditor::focusedOutlineColourId,palette.out);
        input->setColour(juce::TextEditor::highlightColourId,palette.out.withAlpha(.22f));input->setColour(juce::TextEditor::highlightedTextColourId,palette.ink);
    }
}
void DuckPocketAudioProcessorEditor::captureActivationBackdrop(){
    if(capturingBlur||getWidth()<8||getHeight()<8)return;
    // The modal itself must not be part of the snapshot. Alpha keeps keyboard
    // focus intact while the background is captured on the message thread.
    const auto oldAlpha=activationPanel.getAlpha();const float oldMix=bypassMix;
    activationPanel.setOpaque(false);activationPanel.setAlpha(0);capturingBlur=true;bypassMix=0;
    auto source=createComponentSnapshot(getLocalBounds(),true,.5f);
    bypassMix=oldMix;capturingBlur=false;activationPanel.setAlpha(oldAlpha);activationPanel.setOpaque(true);
    activationBackdropDirty=false;
    if(!source.isValid())return;
    const int w=source.getWidth(),h=source.getHeight();
    juce::Image horizontal(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    juce::Image soft(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    const int radius=juce::jmax(2,juce::roundToInt(float(getWidth())/800.f*5.f));
    for(int pass=0;pass<3;++pass){PocketSoftwareGlow::boxBlur(pass==0?source:soft,horizontal,true,radius);PocketSoftwareGlow::boxBlur(horizontal,soft,false,radius);}
    activationPanel.backdrop=soft;activationPanel.palette=look.tokens();activationPanel.repaint();
}
juce::RectangleList<int> DuckPocketAudioProcessorEditor::bypassBlurRegions() const{
    juce::RectangleList<int> regions(getLocalBounds());
    regions.subtract(scaled(0,0,124,48));
    regions.subtract(settingsButton.getBounds());
    regions.subtract(bypassButton.getBounds());
    return regions;
}
void DuckPocketAudioProcessorEditor::paintOverChildren(juce::Graphics& g){
    if(capturingBlur||activationPanel.isVisible()||updatePanel.isVisible()||bypassMix<.5f||!blurredSnapshot.isValid())return;
    juce::Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(bypassBlurRegions());
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(blurredSnapshot,blurArea.toFloat(),juce::RectanglePlacement::stretchToFit);
    g.setColour((look.isDark()?juce::Colours::black:juce::Colours::white).withAlpha(.18f));g.fillRect(blurArea);
    const auto centre=blurArea.toFloat().translated(0,-float(blurArea.getHeight())*.05f);
    const float size=juce::jmax(34.f,float(getWidth())/18.f);
    const auto ink=look.isDark()?juce::Colours::white:juce::Colour(0xff202124);
    g.setColour((look.isDark()?juce::Colours::black:juce::Colours::white).withAlpha(.55f));g.setFont(uiFont(size));g.drawText("BYPASSED",centre.translated(0,2),juce::Justification::centred);
    text(g,"BYPASSED",centre,size,ink,juce::Justification::centred,look.isDark()?.1f:0.f);
}
void DuckPocketAudioProcessorEditor::parentHierarchyChanged(){
#if JUCE_WINDOWS
    if(preferences&&preferences->containsKey("duckPocket.ui.windowsRenderer.v1")){
        const auto name=preferences->getValue("duckPocket.ui.windowsRenderer.v1");
        juce::MessageManager::callAsync([safe=juce::Component::SafePointer<DuckPocketAudioProcessorEditor>(this),name]{
            if(safe)safe->setWindowsRenderer(name,false);
        });
    }
#endif
#if DUCK_ENABLE_OPENGL && ! JUCE_WINDOWS
    if(getPeer()&&preferences&&preferences->getBoolValue("duckPocket.ui.opengl.v3",false)&&!glowRenderer)setOpenGL(true,false);
#endif
}
#if JUCE_WINDOWS
void DuckPocketAudioProcessorEditor::setWindowsRenderer(const juce::String& name,bool persist){
    auto* peer=getPeer();if(peer==nullptr)return;
    const auto names=peer->getAvailableRenderingEngines();
    const int index=names.indexOf(name);
    if(index<0)return; // Preserve JUCE's default when a stored backend is unavailable.
    if(peer->getCurrentRenderingEngine()!=index){
        peer->setCurrentRenderingEngine(index);
        gainFillTexture=juce::SoftwareImageType().convert(gainFillTexture);
        blurredSnapshot={};invalidateChrome();
        for(auto* child:getChildren())child->repaint();
    }
    if(persist&&preferences){
        const int actual=peer->getCurrentRenderingEngine();
        if(juce::isPositiveAndBelow(actual,names.size())){
            preferences->setValue("duckPocket.ui.windowsRenderer.v1",names[actual]);
            preferences->saveIfNeeded();
        }
    }
}
#endif
#if DUCK_ENABLE_OPENGL
void DuckPocketAudioProcessorEditor::setOpenGL(bool enabled,bool persist){
#if JUCE_WINDOWS
    // Native peer probe crashes with 0xC0000005 before graceful GL fallback.
    enabled=false;
#endif
    if(enabled&&glowRenderer)return;
    if(glowRenderer){glowRenderer->stop();glowRenderer.reset();}
    lastGpuFrame.reset();for(auto& phosphor:gpuPhosphor)phosphor.reset();glWasReady=false;setOpaque(!enabled);
    if(enabled&&getPeer()){glowRenderer=std::make_unique<PocketGlowRenderer>();glAttachTime=juce::Time::getMillisecondCounterHiRes();glowRenderer->attach(*this);}
    if(persist&&preferences){preferences->setValue("duckPocket.ui.opengl.v3",enabled);preferences->saveIfNeeded();}
    invalidateChrome();
}
#endif
bool DuckPocketAudioProcessorEditor::keyPressed(const juce::KeyPress& key){
    return updatePanel.isVisible()&&updatePanel.keyPressed(key);
}
void DuckPocketAudioProcessorEditor::syncUpdateNotice(){
    if(!updateView)return;
    const bool eligible=isShowing()&&!activationPanel.isVisible();
    updateView->eligible.store(eligible);
    const auto notice=pocket::updates::Service::notice(updateView);
    const bool show=eligible&&notice!=nullptr;
    if(show)updatePanel.setVersion(notice->version);
    if(updatePanel.isVisible()!=show){const bool focused=hasKeyboardFocus(true);updatePanel.setVisible(show);if(show){updatePanel.toFront(false);if(focused)updatePanel.grabKeyboardFocus();}}
}
void DuckPocketAudioProcessorEditor::frameTick(){
    if(audioProcessor.hasPaidLicense())activationOverride=false;
 const bool showActivation=!audioProcessor.isActivated()||activationOverride;
    if(showActivation!=activationPanel.isVisible()){
        activationPanel.setVisible(showActivation);activationBackdropDirty=true;
        if(!showActivation)activationPanel.backdrop={};
    }
    syncUpdateNotice();
    activateButton.setEnabled(!audioProcessor.onlineActivationBusy());
    trialButton.setEnabled(!audioProcessor.trialExpired());
    if(trialActivation&&audioProcessor.trialExpired())setActivationMode(false);
    trialStartButton.setVisible(trialActivation&&!audioProcessor.trialStarted());
    trialStartButton.setEnabled(!audioProcessor.trialBusy()&&!audioProcessor.trialExpired()&&!audioProcessor.trialStarted()&&trialAgreement.getToggleState());
    activationCloseButton.setVisible(activationOverride&&audioProcessor.isActivated());
    {const auto message=trialActivation?audioProcessor.trialMessage():audioProcessor.onlineActivationMessage();if(message.isNotEmpty()&&message!=lastOnlineMessage){lastOnlineMessage=message;activationStatus.setText(message,juce::dontSendNotification);}}
    if(showActivation){
        if(activationBackdropDirty&&(resizeStamp==0||juce::Time::getMillisecondCounterHiRes()-resizeStamp>100))captureActivationBackdrop();
        PocketTrace discard;while(audioProcessor.popTrace(discard)){}
        return;
    }
    listenButton.setToggleState(audioProcessor.listenSidechain.load(),juce::dontSendNotification);
#if DUCK_ENABLE_OPENGL
    if(glowRenderer){const bool readyGL=glowRenderer->ready.load();if(readyGL&&!glWasReady){glWasReady=true;repaint();}
        if(glowRenderer->failed.load()||(!readyGL&&juce::Time::getMillisecondCounterHiRes()-glAttachTime>2000)){setOpenGL(false);}}
#endif
    if(resizeStamp>0&&juce::Time::getMillisecondCounterHiRes()-resizeStamp>400)saveSize();
    if(triggerStamp>=0){repaint(gainArea);if(juce::Time::getMillisecondCounterHiRes()-triggerStamp>=180)triggerStamp=-1;}
    syncDurationMode();syncAttackRange();
    if(!chromeValid&&resizeStamp>0&&juce::Time::getMillisecondCounterHiRes()-resizeStamp>100)repaint();
    const auto epoch=audioProcessor.traceGeneration.load(std::memory_order_relaxed);
    if(epoch!=traceGeneration){traceGeneration=epoch;cursor=filled=summaryCursor=summaryFilled=0;summaryBin=-1;displayTime=lastClock=lastLatest=lastPacketClock=gapMax=0;gainResume=scopeResume=0;lastPaintedTime=-1;lastVisibleSignalTime=-1;signalPeak=currentReduction=0;for(auto& layer:softwarePlots)layer.reset();
#if DUCK_ENABLE_OPENGL
        for(auto& phosphor:gpuPhosphor)phosphor.reset();
#endif
        triggerStamp=-1;repaint(gainArea);repaint(scopeArea);}
    PocketTrace v;bool fresh=false;const float previousPeak=signalPeak;float framePeak=0;
    // Bound each GUI callback even when an audio producer keeps replenishing
    // the FIFO (e.g. fast offline processing). Never drain an open-ended queue.
    for(int drained=0;drained<8192&&audioProcessor.popTrace(v);++drained){
        if(v.generation!=traceGeneration||!std::isfinite(v.time))continue;
        history[size_t(cursor)]=v;cursor=(cursor+1)%historyCapacity;filled=juce::jmin(filled+1,historyCapacity);
        const auto bin=static_cast<long long>(std::floor(v.time*500.));
        if(bin!=summaryBin){summaryBin=bin;summaryHistory[size_t(summaryCursor)]=v;summaryCursor=(summaryCursor+1)%summaryCapacity;summaryFilled=juce::jmin(summaryFilled+1,summaryCapacity);}
        else {auto& s=summaryHistory[size_t((summaryCursor+summaryCapacity-1)%summaryCapacity)];s.keyLo=juce::jmin(s.keyLo,v.keyLo);s.keyHi=juce::jmax(s.keyHi,v.keyHi);s.outLo=juce::jmin(s.outLo,v.outLo);s.outHi=juce::jmax(s.outHi,v.outHi);s.gain=juce::jmin(s.gain,v.gain);s.time=v.time;}
        if(1.f-v.gain-currentReduction>.035f){const auto stamp=juce::Time::getMillisecondCounterHiRes();if(triggerStamp<0||stamp-triggerStamp>180)triggerStamp=stamp;}
        signalPeak=juce::jmax(std::abs(v.keyLo),std::abs(v.keyHi),std::abs(v.outLo),std::abs(v.outHi));currentReduction=1.f-v.gain;
        framePeak=juce::jmax(framePeak,signalPeak);if(signalPeak>.004f||currentReduction>.001f)lastVisibleSignalTime=v.time;
        fresh=true;
    }
    if(fresh)signalPeak=juce::jmax(framePeak,previousPeak*.78f);
    if(filled>0){
        // Display clock: runs on wall-clock time and is gently steered towards the
        // newest audio timestamp minus a small safety lag. Audio arrives in bursts
        // (one block at a time); following it directly made the scroll speed uneven.
        const double latest=history[size_t((cursor+historyCapacity-1)%historyCapacity)].time;
        const double clock=juce::Time::getMillisecondCounterHiRes()*.001;
        const double dt=lastClock>0.?juce::jlimit(0.,.1,clock-lastClock):0.;lastClock=clock;
        const bool resumed=fresh&&(lastPacketClock<=0.||clock-lastPacketClock>.1);
        if(fresh){if(resumed)gapMax=0.;else if(lastLatest>0.)gapMax=juce::jmax(latest-lastLatest,gapMax*.995);lastLatest=latest;lastPacketClock=clock;}
        const double target=juce::jmax(0.,latest-(resumed?0.:juce::jlimit(0.,.02,gapMax*.5)));
        if(resumed||displayTime<=0.||std::abs(target-displayTime)>.4)displayTime=target;
        else{displayTime+=dt;displayTime+=(target-displayTime)*.06;}
        displayTime=juce::jmin(displayTime,latest);
    }
    // Audio only invalidates the plots: the Influence dial has no live meter.
    const bool target=audioProcessor.parameters.getRawParameterValue("bypass")->load()>.5f||audioProcessor.displayBypass.load();
    if(target!=bypassTarget){
        bypassTarget=target;
        for(auto* c:{static_cast<juce::Component*>(&sidechainRange),static_cast<juce::Component*>(&processingRange),static_cast<juce::Component*>(&midSide),static_cast<juce::Component*>(&listenButton)})c->setEnabled(!target);
        if(target){captureBlurSnapshot();bypassMix=1;}else{bypassMix=0;blurredSnapshot=juce::Image();}
        repaint();return;
    }
    // Repaint the two plot rectangles only, and skip a frozen graph entirely.
    if(bypassMix>0){
        if(!blurredSnapshot.isValid()&&(resizeStamp==0||juce::Time::getMillisecondCounterHiRes()-resizeStamp>100)){
            captureBlurSnapshot();repaint(blurArea);
        }
        return;
    }
    const bool moved=std::abs(displayTime-lastPaintedTime)>1e-7;
    if(!fresh&&!moved)return;
    if(fresh&&signalPeak<=.004f&&currentReduction<=.001f&&displayTime-lastVisibleSignalTime>gainWindow+.2)return;
    lastPaintedTime=displayTime;
    if(!gainFrozen)repaint(gainArea);
    if(!scopeFrozen)repaint(scopeArea);
}


