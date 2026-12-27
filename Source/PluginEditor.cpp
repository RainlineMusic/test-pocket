#include "PluginEditor.h"
#include "UserDefaults.h"
#include "Geist.h"
#include <sstream>
#include <locale>

namespace {
juce::Image graphiteDial(const juce::Image& source){
    if(!source.isValid())return {};
    auto result=source.createCopy();
    juce::Image::BitmapData pixels(result,juce::Image::BitmapData::readWrite);
    for(int y=0;y<pixels.height;++y)for(int x=0;x<pixels.width;++x){
        const auto src=pixels.getPixelColour(x,y);
        if(src.getAlpha()==0)continue;
        const int luma=(54*src.getRed()+183*src.getGreen()+19*src.getBlue())/256;
        const int v=juce::jmin(250,luma+juce::jmin(luma/2,13));
        pixels.setPixelColour(x,y,juce::Colour::fromRGBA(juce::uint8(v),juce::uint8(v+1),juce::uint8(v+5),src.getAlpha()));
    }
    return result;
}
juce::Font clipFont(float height){
    juce::SharedResourcePointer<DuckGuiFonts> fonts;
    auto& face=fonts->geist;
    if(!face)face=juce::Typeface::createSystemTypefaceFor(geistData,sizeof(geistData));
    return face?juce::Font(juce::FontOptions(face).withHeight(height)):pocketFont(height);
}
}
juce::Font PocketLook::font(float height) const {
    return pocketFont(height);
}
void PocketLook::applyMenuColours(){
    const auto t=tokens();
    setColour(juce::PopupMenu::backgroundColourId,t.chassis);
    setColour(juce::PopupMenu::textColourId,t.ink);
    setColour(juce::PopupMenu::highlightedBackgroundColourId,t.raised);
    setColour(juce::PopupMenu::highlightedTextColourId,t.out);
    setColour(juce::PopupMenu::headerTextColourId,t.muted);
}

InlineSlider::InlineSlider(PocketLook& l):style(l){
    addChildComponent(field);
    field.setJustification(juce::Justification::centred);
    field.setInputRestrictions(24);
    field.setIndents(0,0);
    field.setBorder({1,1,1,1});
    field.setReturnKeyStartsNewLine(false);
    field.onReturnKey=[this]{commit();};
    field.onEscapeKey=[this]{cancelEntry();};
    field.onFocusLost=[this]{cancelEntry();};
}
InlineSlider::~InlineSlider(){
    field.onReturnKey=nullptr;field.onEscapeKey=nullptr;field.onFocusLost=nullptr;
}
void InlineSlider::cancelEntry(){field.setVisible(false);}
void InlineSlider::enablementChanged(){
    if(!isEnabled())cancelEntry();
    juce::Slider::enablementChanged();
}
void InlineSlider::resized(){
    juce::Slider::resized();
    if(field.isVisible()){
        field.setBounds(valueArea());
        field.applyFontToAllText(style.font(field.getHeight()*.65f));
    }
}
void InlineSlider::mouseDoubleClick(const juce::MouseEvent& e){
    if(!isEnabled()||e.mods.isPopupMenu())return;
    if(!e.mods.isAltDown()&&valueArea().contains(e.getPosition()))edit();
    else {cancelEntry();juce::Slider::mouseDoubleClick(e);}
}
void InlineSlider::edit(){
    const auto t=style.tokens();
    field.setColour(juce::TextEditor::backgroundColourId,t.glass);
    field.setColour(juce::TextEditor::textColourId,t.ink);
    field.setColour(juce::TextEditor::focusedOutlineColourId,t.out);
    field.setColour(juce::TextEditor::highlightColourId,t.out.withAlpha(.28f));
    field.setColour(juce::TextEditor::highlightedTextColourId,t.ink);
    field.setBounds(valueArea());
    field.setFont(style.font(field.getHeight()*.65f));
    field.setText(juce::String(getValue()*(balancePercent?100.:1.),getInterval()>=1.?0:getInterval()<.099&&!balancePercent?2:1),false);
    field.setVisible(true);
    if(isShowing())field.grabKeyboardFocus();
    field.selectAll();
}
void InlineSlider::commit(){
    if(!field.isVisible()||!isEnabled())return;
    auto s=field.getText().trim().replace(",",".").replace(juce::String::charToString(0x2212),"-");
    if(s.endsWithChar('%'))s=s.dropLastCharacters(1);
    else if(s.endsWithIgnoreCase("dB")||s.endsWithIgnoreCase("ms"))s=s.dropLastCharacters(2);
    std::istringstream input(s.toStdString());input.imbue(std::locale::classic());
    double value=0;char extra=0;
    if(!(input>>value)||!std::isfinite(value)||(input>>extra)){
        field.setColour(juce::TextEditor::focusedOutlineColourId,juce::Colour(0xffff5555));
        field.selectAll();return;
    }
    if(balancePercent)value*=.01;
    cancelEntry();
    juce::Slider::ScopedDragNotification gesture(*this);
    setValue(juce::jlimit(getMinimum(),getMaximum(),value),juce::sendNotificationSync);
}

namespace {
juce::ColourGradient traceFade(juce::Colour colour){return {colour.withMultipliedAlpha(.08f),50.f,0.f,colour,750.f,0.f,false};}
juce::Font uiFont(float size){return pocketFont(size);}
// Written as raw UTF-8 bytes on purpose: a \u escape in a narrow literal gets
// transcoded to the compiler's execution charset (MSVC without /utf-8 turns it
// into '?'), which is exactly how the dials lost their infinity sign.
constexpr const char* kInfinity="\xe2\x88\x9e";
constexpr const char* kMinusInfinity="-\xe2\x88\x9e";
void text(const PocketLook& look,juce::Graphics& g,const juce::String& s,juce::Rectangle<float> r,float size,juce::Colour c,int align=juce::Justification::centredLeft,float glow=0.f){
    g.setFont(look.font(juce::jmax(13.2f,size)));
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
    if(theme==PocketTheme::Neon)return juce::Colour(neon);
    if(theme==PocketTheme::Graphite||theme==PocketTheme::SolidDark)return juce::Colour(dark);
    if(theme==PocketTheme::SolidWhite)return juce::Colour(white);
    // Amber: preserve the semantic brightness/alpha of the dark palette while
    // moving it onto the warm brown/orange ramp from the reference UI.
    const auto source=juce::Colour(dark?dark:neon);
    const float b=source.getPerceivedBrightness();
    const float sat=juce::jmap(b,0.f,1.f,.72f,.20f);
    const float value=juce::jlimit(.025f,1.f,b*.93f+.018f);
    return juce::Colour::fromHSV(.078f,sat,value,source.getFloatAlpha());
}
juce::Colour PocketLook::ink() const{return tokens().ink;}
juce::Colour PocketLook::muted() const{return tokens().muted;}
juce::Colour PocketLook::accent() const{return theme==PocketTheme::Graphite?tokens().key:theme==PocketTheme::Amber?juce::Colour(0xffff7126):pick(0xff35d6dc,0xffe8e8e8,0xff2f74d0);}
juce::Colour PocketLook::accent2() const{return theme==PocketTheme::Amber?juce::Colour(0xffffd164):(isNeon()?juce::Colour(0xff35d6dc):accent());}
juce::Colour PocketLook::themedAccent(juce::uint32 neon) const {return isAmber()?(juce::Colour(neon).getHue()>.3f?juce::Colour(0xffffd164):juce::Colour(0xffff7126)):juce::Colour(neon);}
juce::Font PocketLook::getTextButtonFont(juce::TextButton&,int){return uiFont(15);}
void PocketLook::drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour&,bool hover,bool down){
    if(bool(button.getProperties().getWithDefault("pocket.activationText",false))){
        const bool action=bool(button.getProperties().getWithDefault("action",false));
        const bool code=bool(button.getProperties().getWithDefault("code",false));
        const auto r=button.getLocalBounds().toFloat();
        const auto base=juce::Colour(action?0xffe4e6ea:code?0xff17181b:button.getToggleState()?0xff414349:0xff17181b);
        g.setColour((down?base.darker(.1f):hover?base.brighter(.07f):base).withAlpha(button.isEnabled()?1.f:.42f));
        g.fillRoundedRectangle(r,2.f);
        if(code){g.setColour(juce::Colour(hover?0xff888a90:0xff484a50));g.drawRoundedRectangle(r.reduced(.5f),2,1);}
        return;
    }
    if(button.getButtonText()=="expand")return;
    const auto t=tokens();auto r=button.getLocalBounds().toFloat().reduced(1);
    if(button.getButtonText()=="freeze"||button.getButtonText()=="listen")r=r.withSizeKeepingCentre(r.getWidth()*20.2746f/32.f,r.getHeight()*20.2746f/32.f);
    g.setColour(hover?t.raised.brighter(.12f):t.raised);g.fillRoundedRectangle(r,2.5f);
    g.setColour(down?t.ink:t.out.withAlpha(.75f));g.drawRoundedRectangle(r,2.5f,1.2f);
}
void PocketLook::drawButtonText(juce::Graphics& g,juce::TextButton& b,bool,bool){
    if(bool(b.getProperties().getWithDefault("pocket.activationText",false))){
        const float scale=float(b.getProperties().getWithDefault("pocket.activationScale",1.5f));
        const bool action=bool(b.getProperties().getWithDefault("action",false));
        const bool code=bool(b.getProperties().getWithDefault("code",false));
        g.setColour(juce::Colour(action?0xff191a1d:code||b.getToggleState()?0xffeff0f3:0xffcdcfd4));
        g.setFont(pocketFont((code?12.f:12.5f)*scale));
        auto area=b.getLocalBounds().reduced(juce::roundToInt((code?10:4)*scale),0);
        if(code){
         auto icon=area.removeFromRight(juce::roundToInt(19*scale)).toFloat();
         const float x=icon.getX(),y=icon.getCentreY()-7*scale;
         g.setColour(juce::Colour(0xffadafb6));g.drawRoundedRectangle(x+5*scale,y+4*scale,9*scale,10*scale,scale,scale);
         g.drawLine(x+scale,y,x+10*scale,y,scale);g.drawLine(x+scale,y,x+scale,y+10*scale,scale);
         g.setColour(juce::Colour(0xffeff0f3));
        }
        g.drawFittedText(b.getButtonText(),area,code?juce::Justification::centredLeft:juce::Justification::centred,1);return;
    }
    auto r=b.getLocalBounds().toFloat();auto name=b.getButtonText();
    if(name=="freeze"||name=="listen")r=r.withSizeKeepingCentre(r.getWidth()*20.2746f/32.f,r.getHeight()*20.2746f/32.f);
    const auto controlInk=isDark()?tokens().out:ink();
    auto c=r.getCentre();float s=juce::jmin(r.getWidth(),r.getHeight())/40;juce::Path p;
    if(name=="expand"){
        const float direction=b.getToggleState()?-1.f:1.f;
        p.startNewSubPath(c.x-10*s,c.y-3*s*direction);p.lineTo(c.x,c.y+3*s*direction);p.lineTo(c.x+10*s,c.y-3*s*direction);juce::Path outline;juce::PathStrokeType(1.7f*s).createStrokedPath(outline,p);
        juce::DropShadow(ink().withAlpha(.30f),7,{0,0}).drawForPath(g,outline);
        juce::DropShadow(ink().withAlpha(.55f),3,{0,0}).drawForPath(g,outline);
        stroke(g,p,ink().brighter(.2f),1.7f*s);return;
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
    auto t=tokens();
    const float scale=float(slider.getWidth())/670.f;
    const float cy=float(y)+float(h)*.5f,left=style==juce::Slider::TwoValueHorizontal?minPos:float(x),right=style==juce::Slider::TwoValueHorizontal?maxPos:pos;
    const auto light=theme==PocketTheme::SolidDark?juce::Colour(0xffe2f5f8):(theme!=PocketTheme::Graphite&&slider.getName()=="key"?t.key:t.out);
    g.setColour(t.glass.darker(.6f));g.fillRoundedRectangle(float(x),cy-4*scale,float(w),8*scale,3*scale);
    g.setColour(t.border.withAlpha(.6f));g.drawLine(float(x),cy+4*scale,float(x+w),cy+4*scale,.6f*scale);
    g.setColour(light.withAlpha(.18f));g.fillRoundedRectangle(left,cy-6*scale,juce::jmax(.1f,right-left),12*scale,4*scale);
    g.setColour(light);g.fillRect(left,cy-2.5f*scale,juce::jmax(.1f,right-left),5*scale);
    auto thumb=[&](float px){auto r=juce::Rectangle<float>(13*scale,13*scale).withCentre({px,cy});
        g.setColour(juce::Colours::black.withAlpha(.45f));g.fillRoundedRectangle(r.translated(scale,2*scale),2*scale);
        g.setGradientFill(juce::ColourGradient(t.out.interpolatedWith(t.raised,.6f),r.getX(),r.getY(),t.glass,r.getRight(),r.getBottom(),false));g.fillRoundedRectangle(r,2*scale);
        g.setColour(t.ink.withAlpha(.25f));g.drawRoundedRectangle(r,2*scale,.65f*scale);};
    if(style==juce::Slider::TwoValueHorizontal){thumb(minPos);thumb(maxPos);}else thumb(pos);
}
ModernDial::ModernDial(PocketLook& l,juce::String t,juce::String,juce::String u,juce::uint32 a,bool inf,bool infMin,bool compactDial,juce::String infLabel):InlineSlider(l),look(l),title(t),unit(u),infinity(inf),compact(compactDial){balancePercent=unit=="balance";juce::ignoreUnused(a,infMin,infLabel);setSliderStyle(juce::Slider::RotaryVerticalDrag);setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);setName(t);setWantsKeyboardFocus(true);}
void ModernDial::paint(juce::Graphics& g){
    const auto t=look.tokens();const float designWidth=compact?132.f:240.f,designHeight=compact?135.f:250.f;
    const float factor=float(getWidth())/designWidth;
    const float scale=g.getInternalContext().getPhysicalPixelScaleFactor();
    const int pw=juce::jmax(1,juce::roundToInt(getWidth()*scale)),ph=juce::jmax(1,juce::roundToInt(getHeight()*scale));
    const juce::Point<float> centre=compact?juce::Point<float>{66.26f,75.40f}:juce::Point<float>{119.27f,135.27f};
    const float radius=compact?49.68f:97.5f,faceRadius=compact?31.34f:60.f;
    if(!body.isValid()||body.getWidth()!=pw||body.getHeight()!=ph||bodyTheme!=look.theme||std::abs(bodyScale-scale)>.001f){
        body=juce::Image(juce::Image::ARGB,pw,ph,true,juce::SoftwareImageType());bodyTheme=look.theme;bodyScale=scale;
        ringValue=std::numeric_limits<double>::quiet_NaN();juce::Graphics bg(body);bg.addTransform(juce::AffineTransform::scale(scale*factor));
        if(look.theme==PocketTheme::Graphite||look.theme==PocketTheme::SolidDark){
            static const auto large=juce::SoftwareImageType().convert(juce::ImageFileFormat::loadFrom(BinaryData::DialLarge_png,BinaryData::DialLarge_pngSize));
            static const auto small=juce::SoftwareImageType().convert(juce::ImageFileFormat::loadFrom(BinaryData::DialSmall_png,BinaryData::DialSmall_pngSize));
            bg.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            const auto target=juce::Rectangle<float>(0,0,designWidth,designHeight);
            if(look.theme==PocketTheme::Graphite){
                // Share the original bevels, alpha and geometry. Tint once per source size.
                static const auto graphiteLarge=graphiteDial(large);
                static const auto graphiteSmall=graphiteDial(small);
                bg.drawImage(compact?graphiteSmall:graphiteLarge,target,juce::RectanglePlacement::stretchToFit);
            }else{
                bg.drawImage(compact?small:large,target,juce::RectanglePlacement::stretchToFit);
                bg.setGradientFill(juce::ColourGradient(juce::Colour(0xff142837).withAlpha(.16f),centre.x-radius,centre.y-radius,juce::Colour(0xff020b13).withAlpha(.40f),centre.x+radius,centre.y+radius,false));
                bg.fillEllipse(centre.x-radius,centre.y-radius,2*radius,2*radius);
            }
        }else{
            auto rim=juce::Rectangle<float>(2*radius,2*radius).withCentre(centre);
            bg.setGradientFill(juce::ColourGradient(t.raised.brighter(.2f),centre.x-radius,centre.y-radius,t.glass.darker(.15f),centre.x+radius,centre.y+radius,false));bg.fillEllipse(rim);
            bg.setColour(t.glass.darker(.5f));bg.drawEllipse(rim,compact?5.f:6.f);
            auto face=juce::Rectangle<float>(2*faceRadius,2*faceRadius).withCentre(centre);
            bg.setGradientFill(juce::ColourGradient(t.glass,centre.x-faceRadius,centre.y-faceRadius,t.raised,centre.x+faceRadius,centre.y+faceRadius,false));bg.fillEllipse(face);
            bg.setColour(t.border);bg.drawEllipse(face,1.5f);
        }
        const char* data=title=="Influence"?BinaryData::TitleInfluence_svg:(title=="Duration"?BinaryData::TitleDuration_svg:(title=="Output"?BinaryData::TitleOutput_svg:BinaryData::TitleMS_svg));
        const int length=title=="Influence"?BinaryData::TitleInfluence_svgSize:(title=="Duration"?BinaryData::TitleDuration_svgSize:(title=="Output"?BinaryData::TitleOutput_svgSize:BinaryData::TitleMS_svgSize));
        heading=title=="Attack"?nullptr:juce::Drawable::createFromImageData(data,size_t(length));
        if(title=="Attack"){
            heading.reset();
            juce::GlyphArrangement glyphs;glyphs.addLineOfText(look.font(compact?14.f:19.f),title,0,0);const float width=glyphs.getBoundingBox(0,-1,true).getWidth(),r=radius+11.f;
            bg.setColour(t.ink);for(int i=0;i<glyphs.getNumGlyphs();++i){const auto& glyph=glyphs.getGlyph(i);juce::Path path;glyph.createPath(path);const float x=glyph.getBounds().getCentreX(),angle=(x-width*.5f)/r;bg.fillPath(path,juce::AffineTransform::translation(-x,0).rotated(angle).translated(centre.x+std::sin(angle)*r,centre.y-std::cos(angle)*r));}
        }
        if(heading){heading->replaceColour(juce::Colour(0xffced6e2),t.ink);heading->draw(bg,1.f);}
    }
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);g.drawImageTransformed(body,juce::AffineTransform::scale(1.f/bodyScale));
    // Cache the blurred ring independently; audio-driven metering never rebuilds it.
    const float proportion=float(valueToProportionOfLength(getValue()));
    if(!ringImage.isValid()||ringValue!=double(proportion)||ringImage.getWidth()!=pw||ringImage.getHeight()!=ph){
        ringValue=double(proportion);ringImage=juce::Image(juce::Image::ARGB,pw,ph,true,juce::SoftwareImageType());juce::Graphics rg(ringImage);rg.addTransform(juce::AffineTransform::scale(scale*factor));
        const float start=juce::MathConstants<float>::pi,end=start+juce::MathConstants<float>::twoPi*proportion;
        const auto colour=look.theme==PocketTheme::SolidDark?juce::Colour(0xfff5f8ff):(title=="Influence"||title=="Output"?t.out:t.neutral);
        juce::Path arc;
        if(proportion>=.99999f)arc.addEllipse(centre.x-radius,centre.y-radius,2*radius,2*radius);
        else if(proportion>0)arc.addCentredArc(centre.x,centre.y,radius,radius,0,start,end,true);
        // Rasterised once per value/size/theme, no idle glow animation.
        if(!arc.isEmpty()){
            juce::Path outline;juce::PathStrokeType(compact?4.2f:4.6f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded).createStrokedPath(outline,arc);
            juce::DropShadow(colour.withAlpha(.5f),14,{0,0}).drawForPath(rg,outline);
            juce::DropShadow(colour.withAlpha(.9f),5,{0,0}).drawForPath(rg,outline);
            stroke(rg,arc,colour,compact?4.2f:4.6f);
        }
        const float inner=faceRadius+8.f,outer=inner+(compact?9.f:16.f);
        rg.setColour(t.ink.withAlpha(.75f));rg.drawLine(centre.x+inner*std::sin(end),centre.y-inner*std::cos(end),centre.x+outer*std::sin(end),centre.y-outer*std::cos(end),1.2f);
    }
    g.drawImageTransformed(ringImage,juce::AffineTransform::scale(1.f/bodyScale));
    juce::Graphics::ScopedSaveState save(g);g.addTransform(juce::AffineTransform::scale(factor));
    if(emphasis>.001f){g.setColour(t.ink.withAlpha(emphasis*.10f));g.drawEllipse(centre.x-faceRadius,centre.y-faceRadius,2*faceRadius,2*faceRadius,1.f);}
    const auto value=displayedValue();
    g.setFont(look.font(valueTextHeight(value)/factor));g.setColour(t.ink);
    g.drawText(value,juce::Rectangle<float>{centre.x-faceRadius,centre.y-(compact?15.f:17.5f),2*faceRadius,compact?25.f:35.f},juce::Justification::centred);
    const auto detail=displayedDetail();
    if(detail.isEmpty())return;
    g.setFont(look.font(compact?11.f:13.f));g.setColour(t.muted);g.drawText(detail,juce::Rectangle<float>{centre.x-faceRadius,centre.y+(compact?8.f:17.f),2*faceRadius,20.f},juce::Justification::centred);
}

DuckPocketAudioProcessorEditor::DuckPocketAudioProcessorEditor(DuckPocketAudioProcessor& p):AudioProcessorEditor(&p),audioProcessor(p){
    juce::PropertiesFile::Options o;o.applicationName="DuckPocket";o.filenameSuffix="settings";o.folderName="RainlineMusic";o.osxLibrarySubFolder="Application Support";preferences=std::make_unique<juce::PropertiesFile>(o);
    setTheme(savedTheme(pocket::UserDefaults::theme(preferences->getValue("duckPocket.ui.theme",preferences->getValue("phasePocket.ui.theme","")))),false);
    gainWindow=pocket::UserDefaults::graphWindow(preferences->getDoubleValue("duckPocket.ui.graphWindow",preferences->getDoubleValue("duckPocket.ui.gainWindow",1.)));scopeWindow=gainWindow;
    setLookAndFeel(&look);setOpaque(true);setResizable(true,true);
    for(auto* c:std::initializer_list<juce::Component*>{&influence,&duration,&attack,&outputGain,&sidechainRange,&processingRange,&midSide,&settingsButton,&bypassButton,&freezeButton,&expandButton,&listenButton})addAndMakeVisible(c);
    influenceAttach=std::make_unique<SliderAttachment>(p.parameters,"amount",influence);durationIsRelative=p.parameters.getRawParameterValue("relativeDuration")->load()>.5f;duration.setDurationMode(durationIsRelative);durationAttach=std::make_unique<SliderAttachment>(p.parameters,durationIsRelative?"durationPercent":"duration",duration);duration.setDoubleClickReturnValue(true,durationIsRelative?100:2000);outputAttach=std::make_unique<SliderAttachment>(p.parameters,"outputGain",outputGain);outputGain.setDoubleClickReturnValue(true,0);mixAttach=std::make_unique<SliderAttachment>(p.parameters,"mix",mix);attack.setDoubleClickReturnValue(true,5);attack.onDragStart=[this]{audioProcessor.parameters.getParameter("legacyAttack")->setValueNotifyingHost(0);attackGesture=true;if(attackAttach)attackAttach->beginGesture();};attack.onDragEnd=[this]{if(attackAttach)attackAttach->endGesture();attackGesture=false;};attack.onValueChange=[this]{if(updatingAttack||!attackAttach)return;audioProcessor.parameters.getParameter("legacyAttack")->setValueNotifyingHost(0);if(attackGesture)attackAttach->setValueAsPartOfGesture(float(attack.getValue()));else attackAttach->setValueAsCompleteGesture(float(attack.getValue()));};syncAttackRange();influence.setDoubleClickReturnValue(true,100);midSide.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);midSide.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);midSide.setDoubleClickReturnValue(true,0);msAttach=std::make_unique<SliderAttachment>(p.parameters,"msBalance",midSide);midSide.onValueChange=[this]{midSide.repaint();};
    bypassButton.setClickingTogglesState(true);bypassAttach=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.parameters,"bypass",bypassButton);settingsButton.onClick=[this]{showSettingsMenu();};
    listenButton.setClickingTogglesState(true);listenButton.onClick=[this]{audioProcessor.listenSidechain.store(listenButton.getToggleState());};
    // One button freezes and resumes both graphs at once.
    freezeButton.setClickingTogglesState(true);
    freezeButton.onClick=[this]{setFrozen(freezeButton.getToggleState());};
    auto setupRange=[](juce::Slider& s){s.setSliderStyle(juce::Slider::TwoValueHorizontal);s.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);s.setRange(20,20000,0.);};setupRange(sidechainRange);setupRange(processingRange);sidechainRange.setName("key");processingRange.setName("out");midSide.setName("neutral");
    lowAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("scLow"),[this](float){syncRange();});highAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("scHigh"),[this](float){syncRange();});lowAttach->sendInitialUpdate();highAttach->sendInitialUpdate();
    sidechainRange.onDragStart=[this]{rangeGesture=true;lowAttach->beginGesture();highAttach->beginGesture();};sidechainRange.onValueChange=[this]{float a=float(sidechainRange.getMinValue()),b=float(sidechainRange.getMaxValue());repaint(scaled(48,792,704,48));if(rangeGesture){lowAttach->setValueAsPartOfGesture(a);highAttach->setValueAsPartOfGesture(b);}else{lowAttach->setValueAsCompleteGesture(a);highAttach->setValueAsCompleteGesture(b);}};sidechainRange.onDragEnd=[this]{lowAttach->endGesture();highAttach->endGesture();rangeGesture=false;syncRange();};sidechainRange.onResetMin=[this]{lowAttach->setValueAsCompleteGesture(20);syncRange();};sidechainRange.onResetMax=[this]{highAttach->setValueAsCompleteGesture(20000);syncRange();};
    processLowAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("processLow"),[this](float){syncProcessingRange();});processHighAttach=std::make_unique<juce::ParameterAttachment>(*p.parameters.getParameter("processHigh"),[this](float){syncProcessingRange();});processLowAttach->sendInitialUpdate();processHighAttach->sendInitialUpdate();
    processingRange.onDragStart=[this]{processRangeGesture=true;processLowAttach->beginGesture();processHighAttach->beginGesture();};processingRange.onValueChange=[this]{float a=float(processingRange.getMinValue()),b=float(processingRange.getMaxValue());repaint(scaled(48,839,704,48));if(processRangeGesture){processLowAttach->setValueAsPartOfGesture(a);processHighAttach->setValueAsPartOfGesture(b);}else{processLowAttach->setValueAsCompleteGesture(a);processHighAttach->setValueAsCompleteGesture(b);}};processingRange.onDragEnd=[this]{processLowAttach->endGesture();processHighAttach->endGesture();processRangeGesture=false;syncProcessingRange();};processingRange.onResetMin=[this]{processLowAttach->setValueAsCompleteGesture(20);syncProcessingRange();};processingRange.onResetMax=[this]{processHighAttach->setValueAsCompleteGesture(20000);syncProcessingRange();};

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
    activationPanel.addChildComponent(accountLink);
    for(auto* b:{&activateButton,&chooseLicenseButton,&trialStartButton})b->getProperties().set("action",true);
    copyDeviceButton.getProperties().set("code",true);
    activationStatus.onTextChange=[this]{if(activationPanel.isVisible()&&getWidth()>0)resized();};
    activationTitle.setFont(pocketFont(19,false,true));activationMessage.setFont(uiFont(12));licenseInput.setFont(uiFont(13));deviceCodeInput.setFont(uiFont(11));deviceCodeLabel.setFont(uiFont(12));
    activationTitle.setText("Duck Pocket",juce::dontSendNotification);activateButton.setButtonText("Activate");
    activationTitle.setJustificationType(juce::Justification::centred);
    activationMessage.setJustificationType(juce::Justification::centred);
    activationStatus.setJustificationType(juce::Justification::centred);
    licenseInput.setMultiLine(false);licenseInput.setInputRestrictions(64);licenseInput.setTextToShowWhenEmpty("DUCK-XXXX-XXXX-XXXX-XXXX",juce::Colours::grey);
    copyDeviceButton.setButtonText(pocket::displayDeviceCode(audioProcessor.licenseDeviceCode()));
    deviceCodeInput.setText(copyDeviceButton.getButtonText(),false);
    for(auto* input:{&licenseInput,&deviceCodeInput}){input->setIndents(8,6);input->setScrollbarsShown(false);}
    deviceCodeLabel.setText("Device code",juce::dontSendNotification);
    onlineButton.onClick=[this]{setActivationMode(false);};offlineButton.onClick=[this]{setActivationMode(true);};
    trialButton.onClick=[this]{setTrialMode();};
    trialAgreement.onClick=[this]{trialStartButton.setEnabled(!audioProcessor.trialBusy()&&!audioProcessor.trialStarted()&&trialAgreement.getToggleState());};
    trialStartButton.onClick=[this]{juce::String error;lastOnlineMessage.clear();if(!audioProcessor.startTrial(trialAgreement.getToggleState(),error))activationStatus.setText(error,juce::sendNotificationSync);};
    activationCloseButton.onClick=[this]{activationOverride=false;};
    copyDeviceButton.onClick=[this]{juce::SystemClipboard::copyTextToClipboard(copyDeviceButton.getButtonText());activationStatus.setText("Device code copied.",juce::sendNotificationSync);};
    activateButton.onClick=[this]{juce::String error;lastOnlineMessage.clear();if(audioProcessor.startOnlineActivation(licenseInput.getText(),error))activationStatus.setText("Activating...",juce::sendNotificationSync);else activationStatus.setText(error,juce::sendNotificationSync);};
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
    addChildComponent(updateLink);
    updateLink.onClick=[this]{
        if(auto notice=pocket::updates::Service::notice(updateView)){
            updatePanel.setVersion(notice->version);
            updatePanel.setVisible(true);updatePanel.toFront(false);
            if(hasKeyboardFocus(true))updatePanel.grabKeyboardFocus();
        }
    };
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
DuckPocketAudioProcessorEditor::~DuckPocketAudioProcessorEditor(){
    vblank.reset();
    updatePanel.onChoice=nullptr;
    updateLink.onClick=nullptr;
    activationStatus.onTextChange=nullptr;
    audioProcessor.updateService().closeEditor(updateView);
    licenseChooser.reset();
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
    deviceCodeInput.setVisible(false);
    accountLink.setVisible(offline&&!audioProcessor.licenseDeviceCode().isEmpty());
    for(auto* c:std::initializer_list<juce::Component*>{&deviceCodeLabel,&copyDeviceButton,&chooseLicenseButton})c->setVisible(offline);
    activationMessage.setText(offline?(audioProcessor.licenseDeviceCode().isEmpty()?"System device ID is unavailable. Contact support.":"Get your file at\nDrop it here or choose a file."):"Enter the license key from your purchase email.",juce::dontSendNotification);
    activationStatus.setText({},juce::sendNotificationSync);
    copyDeviceButton.setEnabled(audioProcessor.licenseDeviceCode().isNotEmpty());lastOnlineMessage.clear();resized();activationPanel.repaint();
}

void DuckPocketAudioProcessorEditor::openActivation(){
    if(audioProcessor.hasPaidLicense())return;
    activationOverride=true;setActivationMode(false);activationPanel.setVisible(true);resized();activationPanel.toFront(false);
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
    activationStatus.setText(audioProcessor.trialMessage(),juce::sendNotificationSync);lastOnlineMessage.clear();resized();
}

void DuckPocketAudioProcessorEditor::importLicense(const juce::File& file){
    juce::String error;if(audioProcessor.importLicenseFile(file,error))activationPanel.setVisible(false);else activationStatus.setText(error,juce::sendNotificationSync);
}

void DuckPocketAudioProcessorEditor::saveSize(){if(!ready||!preferences)return;audioProcessor.editorWidth.store(getWidth());preferences->setValue("duckPocket.ui.compactWidth",getWidth());preferences->saveIfNeeded();resizeStamp=0;}
void DuckPocketAudioProcessorEditor::invalidateChrome(){chromeValid=false;activationBackdropDirty=true;repaint();}
void DuckPocketAudioProcessorEditor::setTheme(PocketTheme t,bool persist){if(t==PocketTheme::SolidWhite)t=PocketTheme::SolidDark;look.theme=t;look.applyMenuColours();updateLink.setColour(juce::HyperlinkButton::textColourId,look.tokens().out);
    if(persist){
        const auto* name=t==PocketTheme::Neon?"neon":t==PocketTheme::Amber?"amber":t==PocketTheme::SolidDark?"solidDark":"graphite";
        pocket::UserDefaults::setTheme(name);
    }
    chromeValid=false;for(auto& layer:softwarePlots)layer.reset();
    const auto tokens=look.tokens();
    const auto gain=PocketTokens::gainColour(t);
    traceFades={traceFade(gain.withAlpha(.43f)),traceFade(gain.brighter(.35f)),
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
void DuckPocketAudioProcessorEditor::showSettingsMenu(){juce::PopupMenu root,window,theme;
    // Keep the popup's LookAndFeel alive even if the host closes the editor.
    auto menuStyle=std::make_shared<PocketLook>();
    menuStyle->theme=look.theme;menuStyle->applyMenuColours();
    root.setLookAndFeel(menuStyle.get());if(audioProcessor.hasActiveTrial()){root.addItem(9900,"Activate");root.addSeparator();}for(size_t i=0;i<windows.size();++i)window.addItem(int(i)+1,timeLabel(windows[i]),true,std::abs(gainWindow-windows[i])<1e-6);theme.addItem(205,"Graphite",true,look.theme==PocketTheme::Graphite);theme.addItem(201,"Neon",true,look.theme==PocketTheme::Neon);theme.addItem(204,"Amber",true,look.theme==PocketTheme::Amber);theme.addItem(202,"Solid Dark",true,look.theme==PocketTheme::SolidDark);root.addSubMenu("Graph window",window);root.addSeparator();root.addSubMenu("Theme",theme);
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
juce::PopupMenu phaseMenu;
auto* phaseParam=audioProcessor.parameters.getParameter("phaseMagic");
const int selectedMode=juce::roundToInt(phaseParam->convertFrom0to1(phaseParam->getValue()));
const auto phaseNames=phaseParam->getAllValueStrings();
for(int i=0;i<phaseNames.size();++i)phaseMenu.addItem(600+i,phaseNames[i],true,selectedMode==i);
root.addSeparator();root.addSubMenu("Phase Magic",phaseMenu);root.addSeparator();root.addItem(301,"Percentage Duration",true,durationIsRelative);root.addItem(302,"Sidechain normalization",true,audioProcessor.parameters.getRawParameterValue("scNormalize")->load()>.5f);root.addSeparator();root.addItem(juce::PopupMenu::Item(juce::String("Duck Pocket ")+JucePlugin_VersionString).setEnabled(false).setColour(look.muted()));auto safe=juce::Component::SafePointer<DuckPocketAudioProcessorEditor>(this);root.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(settingsButton),[safe,rendererNames,menuStyle](int id){juce::ignoreUnused(menuStyle);if(!safe||id==0)return;if(id==9900){safe->openActivation();return;}
#if JUCE_WINDOWS
if(id>=500&&id<500+rendererNames.size()){safe->setWindowsRenderer(rendererNames[id-500],true);return;}
#endif
#if DUCK_ENABLE_OPENGL && ! JUCE_WINDOWS
if(id==401){safe->setOpenGL(safe->glowRenderer==nullptr);return;}
#endif
if(id==302){auto* prm=safe->audioProcessor.parameters.getParameter("scNormalize");prm->beginChangeGesture();prm->setValueNotifyingHost(prm->getValue()>.5f?0.f:1.f);prm->endChangeGesture();return;}if(id>=600&&id<=603){auto* mode=safe->audioProcessor.parameters.getParameter("phaseMagic");
    mode->beginChangeGesture();
    mode->setValueNotifyingHost(mode->convertTo0to1(float(id-600)));
    mode->endChangeGesture();return;}if(id>=1&&id<=6)safe->setHistoryWindow(windows[size_t(id-1)]);else if(id==301){safe->audioProcessor.selectDurationMode(!safe->durationIsRelative);safe->syncDurationMode();}else if(id==205)safe->setTheme(PocketTheme::Graphite);else if(id==201)safe->setTheme(PocketTheme::Neon);else if(id==204)safe->setTheme(PocketTheme::Amber);else if(id==202)safe->setTheme(PocketTheme::SolidDark);});}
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
void DuckPocketAudioProcessorEditor::syncRange(){if(rangeGesture)return;float a=paramValue(audioProcessor.parameters,"scLow"),b=paramValue(audioProcessor.parameters,"scHigh");sidechainRange.setMinAndMaxValues(juce::jmin(a,b),juce::jmax(a,b),juce::dontSendNotification);repaint(scaled(48,792,704,48));}
void DuckPocketAudioProcessorEditor::syncProcessingRange(){if(processRangeGesture)return;float a=paramValue(audioProcessor.parameters,"processLow"),b=paramValue(audioProcessor.parameters,"processHigh");processingRange.setMinAndMaxValues(juce::jmin(a,b),juce::jmax(a,b),juce::dontSendNotification);repaint(scaled(48,839,704,48));}
juce::Rectangle<int> DuckPocketAudioProcessorEditor::scaled(float x,float y,float w,float h) const {float s=float(getWidth())/800;return{juce::roundToInt(x*s),juce::roundToInt(y*s),juce::roundToInt(w*s),juce::roundToInt(h*s)};}
void DuckPocketAudioProcessorEditor::mouseDoubleClick(const juce::MouseEvent& event){
    if(scaled(11,5,112,43).contains(event.getPosition()))audioProcessor.playDuck();
}
void DuckPocketAudioProcessorEditor::resized(){
    // Visual freeze bounds: (1830,1693,48,48) mapped from the 1894px reference.
    // A larger transparent hit box preserves clickability at compact sizes.
    freezeButton.setBounds(scaled(766.98f,709.10f,32,32));settingsButton.setBounds(scaled(716,12,31,31));bypassButton.setBounds(scaled(755,12,31,31));
    influence.setBounds(scaled(60,98.71f,240,250));duration.setBounds(scaled(503,98.71f,240,250));
    attack.setBounds(scaled(334,88.70f,132,135));mix.setBounds(0,0,0,0);outputGain.setBounds(scaled(645,16.65f,63,21.7f));midSide.setBounds(scaled(334,227.70f,132,135));
    expandButton.setBounds(scaled(320,753,160,36));
    listenButton.setVisible(filtersExpanded);listenButton.setBounds(scaled(477,789,32,32));
    updateLink.setBounds(scaled(390,10,165,34));
    updateLink.setFont(look.font(14.f*getWidth()/800.f),false,juce::Justification::centredRight);
    updatePanel.setBounds(getLocalBounds());
    activationPanel.setBounds(getLocalBounds());
    const bool hasStatus=activationStatus.getText().isNotEmpty();
    const float baseHeight=(trialActivation?215.f:offlineActivation?242.f:196.f)+(hasStatus?44.f:0.f);
    const float scale=juce::jmax(.1f,juce::jmin(1.5f,float(getWidth()-24)/456.f,float(getHeight()-24)/baseHeight));
    activationPanel.uiScale=scale;
    const int cardWidth=juce::roundToInt(456*scale),cardHeight=juce::roundToInt(baseHeight*scale);
    activationPanel.card=juce::Rectangle<int>(cardWidth,cardHeight).withCentre(getLocalBounds().getCentre());
    activationPanel.palette=look.tokens();
    const auto card=activationPanel.card;
    auto bounds=[&](float x,float y,float w,float h){return (juce::Rectangle<float>(x,y,w,h)*scale).toNearestInt().translated(card.getX(),card.getY());};
    for(auto* label:{&activationTitle,&activationMessage,&activationStatus,&deviceCodeLabel}){
        label->setBorderSize(juce::BorderSize<int>(0));label->setJustificationType(juce::Justification::centredLeft);
    }
    activationTitle.setBounds(bounds(59,16,310,30));activationCloseButton.setBounds(bounds(375,19,60,24));
    onlineButton.setBounds(bounds(23,62,136,30));offlineButton.setBounds(bounds(160,62,136,30));trialButton.setBounds(bounds(297,62,136,30));
    activationMessage.setBounds(bounds(21,offlineActivation?186:110,offlineActivation?295:414,trialActivation||offlineActivation?37:18));
    activationStatus.setVisible(hasStatus);
    activationStatus.setBounds(hasStatus?bounds(21,baseHeight-57,414,39):juce::Rectangle<int>());
    trialAgreement.setBounds(bounds(21,165,18,22));trialAccept.setBounds(bounds(43,165,72,22));
    trialTerms.setBounds(bounds(115,165,61,22));trialAnd.setBounds(bounds(178,165,26,22));trialPrivacy.setBounds(bounds(204,165,93,22));
    trialStartButton.setBounds(bounds(329,158,106,37));
    const auto agreementFont=clipFont(12*scale);auto linkFont=agreementFont;linkFont.setUnderline(true);
    for(auto* label:{&trialAccept,&trialAnd}){label->setFont(agreementFont);label->setBorderSize(juce::BorderSize<int>(0));label->setJustificationType(juce::Justification::centredLeft);}
    trialTerms.setFont(linkFont,false,juce::Justification::centredLeft);trialPrivacy.setFont(linkFont,false,juce::Justification::centredLeft);
    const auto bodyFont=clipFont(13*scale);
    activationTitle.setFont(clipFont(18*scale).boldened());activationMessage.setFont(bodyFont);
    activationStatus.setFont(agreementFont);deviceCodeLabel.setFont(bodyFont);
    licenseInput.setBounds(bounds(21,138,298,37));activateButton.setBounds(bounds(329,138,106,37));
    licenseInput.setFont(bodyFont);licenseInput.setIndents(juce::roundToInt(10*scale),juce::roundToInt(8*scale));
    deviceCodeLabel.setBounds(bounds(21,110,414,18));copyDeviceButton.setBounds(bounds(21,135,414,37));
    accountLink.setBounds(bounds(122,186,190,19));auto accountFont=bodyFont;accountFont.setUnderline(true);accountLink.setFont(accountFont,false,juce::Justification::centredLeft);
    chooseLicenseButton.setBounds(bounds(329,186,106,37));
    for(auto* button:{&activateButton,&onlineButton,&offlineButton,&copyDeviceButton,&chooseLicenseButton,&trialButton,&trialStartButton,&activationCloseButton})button->getProperties().set("pocket.activationScale",scale);
    updateActivationColours();
    activationBackdropDirty=true;
    activationPanel.toFront(false);
    if(updatePanel.isVisible()&&!activationPanel.isVisible())updatePanel.toFront(false);
    sidechainRange.setVisible(filtersExpanded);processingRange.setVisible(filtersExpanded);
    sidechainRange.setBounds(scaled(65,815,670,28));processingRange.setBounds(scaled(65,862,670,28));
    blurArea=scaled(0,56,800,designHeight()-56).getIntersection(getLocalBounds());gainArea=scaled(32,396,752,160);scopeArea=scaled(32,583,752,160);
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
            g.setGradientFill(traceFades[0]);g.fillPath(fill);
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
        cg.setGradientFill(juce::ColourGradient(t.chassis,400,240,t.chassis.darker(.2f),0,expandedDesignHeight,true));cg.fillRect(0.f,0.f,800.f,expandedDesignHeight);
        if(look.theme==PocketTheme::Graphite){
            auto section=[&](float y,float bottom,juce::uint32 light,juce::uint32 dark){
                cg.setGradientFill(juce::ColourGradient(juce::Colour(light),208.f,y,juce::Colour(dark),800.f,bottom,true));
                cg.fillRect(0.f,y,800.f,bottom-y);
            };
            section(0,54,0xff2e2f33,0xff27282c);
            section(54,390,0xff2e2f33,0xff28292d);
            section(390,744,0xff2b2c30,0xff25262a);
            section(744,expandedDesignHeight,0xff2a2b2f,0xff242529);
        }
        text(look,cg,"output",{565,12,72,31},14,t.ink,juce::Justification::centredRight);
        juce::Random noise(0xD0C);for(int i=0;i<6500;++i){cg.setColour((i%2?juce::Colours::white:juce::Colours::black).withAlpha(.012f));cg.fillRect(float(noise.nextInt(800)),float(noise.nextInt(int(expandedDesignHeight))),1.f,1.f);}
        auto logo=juce::Drawable::createFromImageData(BinaryData::Logo_svg,BinaryData::Logo_svgSize);
        if(logo){logo->replaceColour(juce::Colours::white,t.brand);logo->drawWithin(cg,{11.f,5.f,112.f,43.f},juce::RectanglePlacement::centred,1.f);}
        for(float y:{53.f,390.f,556.f,581.f,744.f}){
            cg.setColour(juce::Colours::black.withAlpha(.5f));cg.fillRect(0.f,y,800.f,3.f);
            cg.setColour(t.ink.withAlpha(.05f));cg.drawLine(0,y+3,800,y+3,.7f);
        }
        auto frame=[&](juce::Rectangle<float> box,bool gain){
            auto plot=juce::Rectangle<float>(box.getX()+18,box.getY()+27,box.getWidth()-52,box.getHeight()-53);
            const auto recess=juce::Rectangle<float>{0,box.getY(),800,box.getHeight()};
            const auto glass=t.glass.darker(.3f);
            cg.setGradientFill(juce::ColourGradient(glass.brighter(.035f),0,recess.getY(),glass.darker(.18f),0,recess.getBottom(),false));cg.fillRect(recess);
            // Cached inner bevel: the graph bed sits below the chassis.
            cg.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(.7f),0,recess.getY(),juce::Colours::transparentBlack,0,recess.getY()+14,false));cg.fillRect(recess.withHeight(14));
            cg.setColour(t.ink.withAlpha(.075f));cg.drawLine(0,recess.getBottom()-.5f,800,recess.getBottom()-.5f,.7f);
            cg.setGradientFill(juce::ColourGradient(t.glass,plot.getX(),plot.getY(),glass,plot.getX(),plot.getBottom(),false));cg.fillRect(plot.expanded(8,0));
            text(look,cg,gain?"GAIN HISTORY":"OSCILLOSCOPE",{box.getX()+18,box.getY()+4,240,22},13,t.ink);
            if(gain)text(look,cg,"GAIN REDUCTION",{box.getRight()-220,box.getY()+4,188,22},11,t.muted,juce::Justification::centredRight);
            else {text(look,cg,"OUT",{box.getRight()-86,box.getY()+4,35,22},11,t.out);text(look,cg,"KEY",{box.getRight()-48,box.getY()+4,35,22},11,t.key);}
            const float top=plot.getY(),bottom=plot.getBottom(),midY=plot.getCentreY(),height=plot.getHeight(),left=plot.getX(),right=plot.getRight(),endS=height*.10f,ringS=height*.04f;
            auto arc=[&](float cx,float bend){juce::Path path;path.startNewSubPath(cx,top);path.quadraticTo(cx+2*bend,midY,cx,bottom);stroke(cg,path,t.major,.8f);};
            arc(left,-endS);arc(left,endS);arc(right,endS);arc(right,-endS);arc(left+plot.getWidth()*.25f,ringS);arc(left+plot.getWidth()*.75f,-ringS);
            cg.setColour(t.major);cg.drawLine(plot.getCentreX(),top,plot.getCentreX(),bottom,.8f);cg.drawLine(left,top,right,top,.8f);cg.drawLine(left,bottom,right,bottom,.8f);
            for(int i=1;i<4;++i){const float u=float(i)/4.f,y=top+u*height,offset=4*endS*u*(1-u);cg.setColour(t.major);cg.drawLine(left+offset,y,right-offset,y,.8f);}
            cg.setGradientFill(juce::ColourGradient(t.glass.withAlpha(.22f),left,midY,t.glass.withAlpha(0.f),right,midY,false));cg.fillRect(plot);
            text(look,cg,gain?"100%":"+1",{right+7,top-9,43,18},11,t.muted);
            text(look,cg,gain?"0%":"-1",{right+7,bottom-9,43,18},11,t.muted);
            const double window=gain?gainWindow:scopeWindow;text(look,cg,"-"+timeLabel(window),{left,box.getBottom()-24,140,20},11,t.muted);text(look,cg,"NOW",{right-80,box.getBottom()-24,80,20},11,t.muted,juce::Justification::centredRight);
        };
        frame({32,396,752,160},true);frame({32,583,752,160},false);
        chromeValid=true;
    }
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
#if DUCK_ENABLE_OPENGL
    juce::Graphics::ScopedSaveState clip(g);
    if(glowRenderer&&glowRenderer->ready.load()&&glowRenderer->presented.load()&&!capturingBlur&&bypassMix<.5f){
        // Component painting overlays OpenGL. Transparent plot apertures expose
        // the GPU-rendered glass/grid/glow; crisp CPU cores remain above it.
        g.excludeClipRegion(scaled(50,423,700,107));g.excludeClipRegion(scaled(50,610,700,107));
    }
#endif
    // Keep one expanded-height chrome cache. Folding clips the bottom; it never
    // stretches the graph bed or regenerates top materials at the same width/DPI.
    // Use the cached image's actual pixel aspect, avoiding an extra fractional
    // Y scale on CoreGraphics when width*905/800 rounds to physical pixels.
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
                nativeChromeRevision=chromeBuildCount;++nativeChromeBuildCount;
            }
            if(nativeChrome.isValid())background=&nativeChrome;
        }
    }
#endif
    g.drawImage(*background,{0,0,float(getWidth()),float(chrome.getHeight())*float(getWidth())/float(chrome.getWidth())},juce::RectanglePlacement::stretchToFit);
}

void DuckPocketAudioProcessorEditor::paintDynamicLabels(juce::Graphics& g){
    for(int i=0;i<2;++i){auto& range=i?processingRange:sidechainRange;const float y=i?839.f:792.f;
        text(look,g,i?"Processing Range":"Sidechain Filter",{230,y,340,26},15,look.ink(),juce::Justification::centred);
        text(look,g,hz(range.getMinValue()),{65,y,160,26},14,look.ink());
        text(look,g,hz(range.getMaxValue()),{575,y,160,26},14,look.ink(),juce::Justification::centredRight);
    }
}

void DuckPocketAudioProcessorEditor::paint(juce::Graphics& g){
    ++paintCount;paintChrome(g);juce::Graphics::ScopedSaveState save(g);g.addTransform(juce::AffineTransform::scale(float(getWidth())/800));

#if DUCK_ENABLE_OPENGL
    if(glowRenderer&&glowRenderer->ready.load()&&!capturingBlur&&bypassMix<.5f){
        if(g.clipRegionIntersects({50,423,700,107})||g.clipRegionIntersects({50,610,700,107})){
        auto frame=std::make_shared<PocketGlowRenderer::Frame>();frame->width=getWidth();frame->height=getHeight();frame->chromeRevision=chromeBuildCount;frame->time=displayTime;frame->frozen=gainFrozen||scopeFrozen;frame->rasterScale=g.getInternalContext().getPhysicalPixelScaleFactor();
        for(int i=0;i<2;++i){const float y=i?583.f:396.f;const juce::Rectangle<float> plot(50,y+27,700,107);auto& layer=frame->plots[size_t(i)];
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
    {for(int i=0;i<2;++i){const float y=i?583.f:396.f;const juce::Rectangle<float> plot(50,y+27,700,107);if(!g.clipRegionIntersects(plot.toNearestInt()))continue;
        // On Windows use the native Graphics context directly, rather than
        // uploading offscreen cores and compositing a full-DPI bloom on CPU.
        graph(g,{32,y,752,160},i==0);
    }}
    if(triggerStamp>=0&&!gainFrozen){const float flash=1.f-float((juce::Time::getMillisecondCounterHiRes()-triggerStamp)/180.);if(flash>0){g.setColour(PocketTokens::gainColour(look.theme).withAlpha(flash*.45f));g.fillRect(748.f,423.f,2.f,107.f);}}
    if(filtersExpanded&&g.clipRegionIntersects({48,792,704,100}))paintDynamicLabels(g);
}
void DuckPocketAudioProcessorEditor::captureBlurSnapshot(){
    if(capturingBlur||blurArea.isEmpty())return;
    capturingBlur=true;const float old=bypassMix;bypassMix=0;
    auto source=createComponentSnapshot(blurArea,true,1.f);
    bypassMix=old;capturingBlur=false;
    if(!source.isValid()||source.getWidth()<8||source.getHeight()<8)return;
    const int w=juce::jmax(16,source.getWidth()/2),h=juce::jmax(16,source.getHeight()/2);
    juce::Image small(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    {juce::Graphics sg(small);sg.setImageResamplingQuality(juce::Graphics::highResamplingQuality);sg.drawImage(source,juce::Rectangle<float>(0,0,float(w),float(h)),juce::RectanglePlacement::stretchToFit);}
    // JUCE 8.0.4 convolution forms out-of-image edge pointers before checking
    // bounds (UBSan on macOS). Reuse the clamped, premultiplied separable blur.
    juce::Image horizontal(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    juce::Image soft(juce::Image::ARGB,w,h,true,juce::SoftwareImageType());
    const int radius=juce::jmax(1,juce::roundToInt(float(getWidth())/800.f*3.f));
    for(int pass=0;pass<3;++pass){PocketSoftwareGlow::boxBlur(pass==0?small:soft,horizontal,true,radius);PocketSoftwareGlow::boxBlur(horizontal,soft,false,radius);}
    blurredSnapshot=soft;
}
void DuckPocketAudioProcessorEditor::updateActivationColours(){
    const auto palette=look.tokens();activationPanel.palette=palette;
    activationTitle.setColour(juce::Label::textColourId,juce::Colour(0xffeff0f3));activationMessage.setColour(juce::Label::textColourId,juce::Colour(0xffc5c6cc));deviceCodeLabel.setColour(juce::Label::textColourId,juce::Colour(0xffc5c6cc));
    activationStatus.setColour(juce::Label::textColourId,juce::Colour(0xffeff0f3));
    trialAgreement.setColour(juce::ToggleButton::textColourId,juce::Colour(0xffeff0f3));trialAgreement.setColour(juce::ToggleButton::tickColourId,juce::Colour(0xffeff0f3));trialAgreement.setColour(juce::ToggleButton::tickDisabledColourId,juce::Colour(0xffc5c6cc));
    for(auto* label:{&trialAccept,&trialAnd})label->setColour(juce::Label::textColourId,juce::Colour(0xffeff0f3));
    accountLink.setColour(juce::HyperlinkButton::textColourId,juce::Colour(0xffeff0f3));
    trialTerms.setColour(juce::HyperlinkButton::textColourId,juce::Colour(0xffeff0f3));trialPrivacy.setColour(juce::HyperlinkButton::textColourId,juce::Colour(0xffeff0f3));
    for(auto* input:{&licenseInput,&deviceCodeInput}){
        input->setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xff17181b));input->setColour(juce::TextEditor::textColourId,juce::Colour(0xffeff0f3));
        input->setColour(juce::TextEditor::outlineColourId,juce::Colour(0xff484a50));input->setColour(juce::TextEditor::focusedOutlineColourId,juce::Colour(0xffeff0f3));
        input->setColour(juce::TextEditor::highlightColourId,juce::Colour(0xffeff0f3).withAlpha(.22f));input->setColour(juce::TextEditor::highlightedTextColourId,juce::Colour(0xffeff0f3));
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
void DuckPocketAudioProcessorEditor::paintOverChildren(juce::Graphics& g){
    if(capturingBlur||updatePanel.isVisible()||activationPanel.isVisible()||bypassMix<.5f||!blurredSnapshot.isValid())return;
    juce::Graphics::ScopedSaveState save(g);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(blurredSnapshot,blurArea.toFloat(),juce::RectanglePlacement::stretchToFit);
    g.setColour((look.isDark()?juce::Colours::black:juce::Colours::white).withAlpha(.18f));g.fillRoundedRectangle(blurArea.toFloat(),12);
    const auto centre=blurArea.toFloat().translated(0,-float(blurArea.getHeight())*.05f);
    const float size=juce::jmax(34.f,float(getWidth())/18.f);
    const auto ink=look.isDark()?juce::Colours::white:juce::Colour(0xff202124);
    g.setColour((look.isDark()?juce::Colours::black:juce::Colours::white).withAlpha(.55f));g.setFont(uiFont(size));g.drawText("BYPASSED",centre.translated(0,2),juce::Justification::centred);
    text(look,g,"BYPASSED",centre,size,ink,juce::Justification::centred,look.isDark()?.1f:0.f);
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
    updateLink.setVisible(eligible&&notice!=nullptr);
    if(!eligible||!notice)updatePanel.setVisible(false);
    else if(updatePanel.isVisible())updatePanel.setVersion(notice->version);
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
    {const auto message=trialActivation?audioProcessor.trialMessage():audioProcessor.onlineActivationMessage();if(!offlineActivation&&message.isNotEmpty()&&message!=lastOnlineMessage){lastOnlineMessage=message;activationStatus.setText(message,juce::sendNotificationSync);}}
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
