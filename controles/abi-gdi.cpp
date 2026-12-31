// Tailles, places, valeurs et signatures que reprennent le faux GDI du banc
// (controles/faux-gdi) et ricochey-natif/src/menu_win/gdi.rs. Compilé avec les
// faux en-têtes, puis avec ceux de MinGW : les deux doivent passer.
#define NOMINMAX
#include <windows.h>
#ifdef __MINGW32__
#include <objidl.h>
#endif
#include <gdiplus.h>
#include <cstddef>
#include <type_traits>
#define PLACE(t,c,n) static_assert(offsetof(t,c)==n)
static_assert(sizeof(LONG)==4&&sizeof(BOOL)==4&&sizeof(COLORREF)==4&&sizeof(HDC)==8&&sizeof(HGDIOBJ)==8);
static_assert(sizeof(POINT)==8&&sizeof(SIZE)==8&&sizeof(RECT)==16);
PLACE(POINT,y,4);PLACE(SIZE,cy,4);PLACE(RECT,top,4);PLACE(RECT,right,8);PLACE(RECT,bottom,12);
static_assert(sizeof(BITMAPINFOHEADER)==40&&offsetof(BITMAPINFO,bmiColors)==40);
PLACE(BITMAPINFOHEADER,biSize,0);PLACE(BITMAPINFOHEADER,biWidth,4);PLACE(BITMAPINFOHEADER,biHeight,8);
PLACE(BITMAPINFOHEADER,biPlanes,12);PLACE(BITMAPINFOHEADER,biBitCount,14);PLACE(BITMAPINFOHEADER,biCompression,16);
PLACE(BITMAPINFOHEADER,biSizeImage,20);PLACE(BITMAPINFOHEADER,biXPelsPerMeter,24);PLACE(BITMAPINFOHEADER,biYPelsPerMeter,28);
PLACE(BITMAPINFOHEADER,biClrUsed,32);PLACE(BITMAPINFOHEADER,biClrImportant,36);
static_assert(RGB(7,11,18)==0x120b07&&BI_RGB==0&&DIB_RGB_COLORS==0&&PS_SOLID==0&&NULL_PEN==8);
static_assert(FW_NORMAL==400&&FW_BOLD==700&&DEFAULT_CHARSET==1&&OUT_DEFAULT_PRECIS==0&&CLIP_DEFAULT_PRECIS==0);
static_assert(ANTIALIASED_QUALITY==4&&DEFAULT_PITCH==0&&FF_SWISS==32&&TRANSPARENT==1&&WINDING==2&&FALSE==0);
static_assert(DT_LEFT==0&&DT_CENTER==1&&DT_VCENTER==4&&DT_SINGLELINE==0x20&&DT_NOPREFIX==0x800&&DT_END_ELLIPSIS==0x8000);
static_assert(sizeof(Gdiplus::PointF)==8&&offsetof(Gdiplus::PointF,Y)==4&&sizeof(Gdiplus::RectF)==16);
static_assert(sizeof(Gdiplus::GdiplusStartupInput)==24);
PLACE(Gdiplus::GdiplusStartupInput,GdiplusVersion,0);PLACE(Gdiplus::GdiplusStartupInput,DebugEventCallback,8);
PLACE(Gdiplus::GdiplusStartupInput,SuppressBackgroundThread,16);PLACE(Gdiplus::GdiplusStartupInput,SuppressExternalCodecs,20);
static_assert(Gdiplus::Ok==0&&Gdiplus::CombineModeReplace==0&&Gdiplus::FillModeAlternate==0&&Gdiplus::WrapModeTile==0);
static_assert(Gdiplus::InterpolationModeHighQualityBicubic==7&&Gdiplus::PixelOffsetModeHalf==4);
// Les surcharges que choisit l'accueil : entiers pour le fond, réels pour la photo.
static_assert(std::is_same_v<Gdiplus::REAL,float>&&std::is_same_v<INT,int>);
// Mêmes signatures, à l'écriture des types près : tailles des arguments et du retour.
template<class> struct Forme;
template<class R,class... A> struct Forme<R WINAPI(A...)>{
    template<unsigned r,unsigned... a> static constexpr bool est=[]{
        if constexpr(sizeof...(a)!=sizeof...(A))return false;
        else return sizeof(std::conditional_t<std::is_void_v<R>,char,R>)==r&&((sizeof(A)==a)&&...);
    }();
};
#define SIGNATURE(f,...) static_assert(Forme<std::remove_reference_t<decltype(f)>>::template est<__VA_ARGS__>)
SIGNATURE(CreateCompatibleDC,8,8);
SIGNATURE(CreateDIBSection,8,8,8,4,8,8,4);
SIGNATURE(SelectObject,8,8,8);
SIGNATURE(DeleteObject,4,8);
SIGNATURE(DeleteDC,4,8);
SIGNATURE(CreateSolidBrush,8,4);
SIGNATURE(FillRect,4,8,8,8);
SIGNATURE(GetStockObject,8,4);
SIGNATURE(Polygon,4,8,8,4);
SIGNATURE(CreatePen,8,4,4,4);
SIGNATURE(Polyline,4,8,8,4);
SIGNATURE(CreateFontW,8,4,4,4,4,4,4,4,4,4,4,4,4,4,8);
SIGNATURE(GetTextExtentPoint32W,4,8,8,4,8);
SIGNATURE(SetTextColor,4,8,4);
SIGNATURE(SetBkMode,4,8,4);
SIGNATURE(DrawTextW,4,8,8,4,8,4);
SIGNATURE(GdiFlush,4);
SIGNATURE(MoveToEx,4,8,4,4,8);
SIGNATURE(LineTo,4,8,4,4);
SIGNATURE(CreatePolygonRgn,8,8,4,4);
SIGNATURE(SaveDC,4,8);
SIGNATURE(SelectClipRgn,4,8,8);
SIGNATURE(RestoreDC,4,8,4);
SIGNATURE(Gdiplus::GdiplusStartup,4,8,8,8);
SIGNATURE(Gdiplus::GdiplusShutdown,1,8);
namespace plat=Gdiplus::DllExports;
SIGNATURE(plat::GdipLoadImageFromFile,4,8,8);
SIGNATURE(plat::GdipGetImageWidth,4,8,8);
SIGNATURE(plat::GdipGetImageHeight,4,8,8);
SIGNATURE(plat::GdipDisposeImage,4,8);
SIGNATURE(plat::GdipCreateFromHDC,4,8,8);
SIGNATURE(plat::GdipDeleteGraphics,4,8);
SIGNATURE(plat::GdipCreateLineBrush,4,8,8,4,4,4,8);
SIGNATURE(plat::GdipFillRectangleI,4,8,8,4,4,4,4);
SIGNATURE(plat::GdipDeleteBrush,4,8);
SIGNATURE(plat::GdipSetInterpolationMode,4,8,4);
SIGNATURE(plat::GdipSetPixelOffsetMode,4,8,4);
SIGNATURE(plat::GdipCreatePath,4,4,8);
SIGNATURE(plat::GdipAddPathPolygon,4,8,8,4);
SIGNATURE(plat::GdipSetClipPath,4,8,8,4);
SIGNATURE(plat::GdipDrawImageRect,4,8,8,4,4,4,4);
SIGNATURE(plat::GdipDeletePath,4,8);
