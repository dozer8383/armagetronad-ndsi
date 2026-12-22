/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2000  Manuel Moos (manuel@moosnet.de)

**************************************************************************

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

***************************************************************************

*/

#include "cockpit/cLabel.h"

#ifndef DEDICATED

#include "rFont.h"
#ifdef __NDS__
#include "rScreen.h"
#include "tSysTime.h"
#endif
#include <numeric>

namespace cWidget {

bool Label::Process(tXmlParser::node cur) {
    if (
        WithTable       ::Process(cur) ||
        WithCoordinates ::Process(cur) ||
        WithCaption     ::Process(cur))
        return true;
    else {
        DisplayError(cur);
        return false;
    }
}

void Label::Render()
{
#ifdef __NDS__
    double const now = tSysTimeFloat();
    if ( now < m_nextUpdate && m_list.Call() )
        return;
    m_nextUpdate = now + .2;
#endif
    // line height and text size; the cockpit sizes (a few percent of the
    // screen) are smaller than the DS bitmap font, so rows would overlap
    float lineHeight = m_size.y;
#ifdef __NDS__
    lineHeight = std::max( lineHeight, 11.f * 2.f / sr_screenHeight );
#endif
    std::deque<std::deque<tString> > contents;
    unsigned maxlen = 0;
    {
        for(std::deque<std::deque<std::deque<tValue::Set> > >::iterator i(m_table.begin()); i!=m_table.end(); ++i) {
            if(i->size() > maxlen) maxlen = i->size();
        }
    }
    std::deque<float> coloumns(maxlen, 0.); //max widths
    {
        for(std::deque<std::deque<std::deque<tValue::Set> > >::iterator i(m_table.begin()); i!=m_table.end(); ++i) {
            contents.push_back(std::deque<tString>());
            std::deque<float>::iterator m(coloumns.begin());
            for(std::deque<std::deque<tValue::Set> >::iterator j(i->begin()); j!=i->end(); ++j, ++m) {
                tColoredString result;
                for(std::deque<tValue::Set>::iterator k(j->begin()); k!=j->end(); ++k) {
                    result += k->GetVal().GetString();
                }
                float size = rTextField::GetTextLength(result, lineHeight, true);
                if(size > *m) {
                    *m = size;
                }
                contents.back().push_back(result);
            }
        }
    }
    tCoord position = m_position;
#ifdef __NDS__
    if ( contents != m_drawn || !( m_drawnAt[0] == m_position ) || !( m_drawnAt[1] == m_size ) )
    {
        m_list.Clear( 0 );
        m_drawn = contents;
        m_drawnAt[0] = m_position;
        m_drawnAt[1] = m_size;
    }
    if ( m_list.Call() )
        return;
    rDisplayListFiller filler( m_list, false );

    // keep the rows on screen (labels near the bottom edge would be pushed off)
    {
        float lowest = position.y - m_table.size() * lineHeight
                       - ( m_captionloc == bottom ? lineHeight : 0 );
        if ( lowest < -.98 )
            position.y += -.98 - lowest;
    }
#endif
    if(m_captionloc != off) {
        int height = m_table.size();
        float width = std::accumulate(coloumns.begin(), coloumns.end(), float()) + (maxlen - 1)*m_size.x;

        tCoord captionloc(position.x + (width-rTextField::GetTextLength(m_caption, lineHeight))/2., 0);
        if(m_captionloc == top) {
            captionloc.y = position.y + lineHeight;
        } else if(m_captionloc) {
            captionloc.y = position.y - height*lineHeight;
        }
        rTextField c(captionloc.x,captionloc.y,lineHeight,sr_fontCockpit);
        c<<m_caption;
    }

    tCoord pos(0.,position.y);
    //now displaying the results
    {
        for(std::deque<std::deque<tString> >::iterator i(contents.begin()); i != contents.end(); ++i) {
            pos.x = position.x;
            std::deque<float>::iterator m(coloumns.begin());
            for(std::deque<tString>::iterator j(i->begin()); j != i->end(); ++j, ++m) {
                rTextField c(pos.x,pos.y,lineHeight, sr_fontCockpit);
                c<<*j;
                pos.x += *m+m_size.x;
            }
            pos.y -= lineHeight;
        }
    }
}

}

#endif
