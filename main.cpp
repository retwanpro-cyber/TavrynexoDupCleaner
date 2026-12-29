#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <wincodec.h>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <atomic>
#include <bit>
#include <cmath>
#include <set>
#include <algorithm>
#include <blake3.h>
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
using std::wstring;
enum {FILES=100,PHOTOS,LANG,ABOUT,ADD,CLR,SCAN,SMART,DEL,SIZE_,SIM,SKIP,LIST};
const UINT DONE=WM_APP+1;
const wchar_t* T[3][18]={
{L"Duplicate files",L"Similar photos",L"العربية",L"About & privacy",L"Add folder",L"Clear folders",L"Start scan",L"Smart select",L"Recycle selected",L"Skip system, app and AppData folders",L"Stop",L"Add a folder to begin.",L"Scanning… files read: ",L"Groups found: ",L"Reclaimable: ",L"File",L"Folder",L"Move the selected files to the Recycle Bin? One copy in each group is always kept."},
{L"الملفات المكررة",L"الصور المتشابهة",L"日本語",L"حول والخصوصية",L"إضافة مجلد",L"مسح المجلدات",L"بدء الفحص",L"تحديد ذكي",L"نقل المحدد للسلة",L"تجاوز ملفات النظام والتطبيقات و AppData",L"إيقاف",L"أضف مجلدًا للبدء.",L"جارٍ الفحص… الملفات المقروءة: ",L"المجموعات: ",L"مساحة يمكن استعادتها: ",L"الملف",L"المجلد",L"نقل الملفات المحددة إلى سلة المحذوفات؟ تبقى نسخة واحدة على الأقل من كل مجموعة."},
{L"重複ファイル",L"類似写真",L"English",L"情報とプライバシー",L"フォルダー追加",L"一覧を消去",L"スキャン開始",L"自動選択",L"ごみ箱へ移動",L"システム・アプリ・AppData を除外",L"停止",L"フォルダーを追加してください。",L"スキャン中… 読み取り数: ",L"グループ数: ",L"解放可能: ",L"ファイル",L"場所",L"選択したファイルをごみ箱に移動しますか？各グループに必ず1つは残ります。"}};
const wchar_t* ABOUTTXT[3]={
L"Tavrynexo Dup Cleaner 1.0\nDeveloper: Radwan Almsora\nFree.\n\nPrivacy: all scanning happens on this PC. No data is collected, stored or sent.",
L"Tavrynexo Dup Cleaner 1.0\nالمطور: رضوان المسوري\nمجاني بالكامل.\n\nالخصوصية: يتم الفحص على جهازك فقط. لا نجمع أي بيانات ولا نخزنها ولا نرسلها.",
L"Tavrynexo Dup Cleaner 1.0\n開発者: Radwan Almsora（رضوان المسوري）\n完全無料。\n\nプライバシー: スキャンはこのPC内だけで行われます。データの収集・保存・送信はしません。"};
struct File{wstring path;ULONGLONG size;int group;uint64_t hash=0;bool sel=false;std::vector<uint32_t> thumb;int sim=100;FILETIME time{};};
enum{TAB=200};int tab=0;std::vector<int> shown;
const wchar_t* C[3][7]={{L"All",L"Documents",L"Images",L"Videos",L"Audio",L"Archives",L"Other"},{L"الكل",L"مستندات",L"صور",L"فيديو",L"صوتيات",L"أرشيفات",L"أخرى"},{L"すべて",L"文書",L"画像",L"動画",L"音声",L"圧縮",L"その他"}};
const COLORREF COL[6]={RGB(226,88,62),RGB(240,180,90),RGB(190,120,210),RGB(235,130,160),RGB(245,225,200),RGB(150,130,160)};
int lang=0,mode=FILES,dpi=96;HWND win,list;HFONT font,big;
std::vector<wstring> roots;std::vector<File> results;std::thread worker;
std::atomic<bool> stop{false},busy{false};std::atomic<int> count{0},phase{0},total{0};std::atomic<ULONGLONG> t0{0},t1{0};
std::set<wstring> locked;int mask=127,sizeSel=1,simSel=1,sortBy=0,zoom=64;bool skipSys=true,skipDesk=true,grid=false,folded=false,view=false;int catOf(const wstring&);
const wchar_t* t(int i){return T[lang][i];}
int S(int v){return MulDiv(v,dpi,96);}
wstring human(ULONGLONG n){const wchar_t* u[]={L"B",L"KB",L"MB",L"GB",L"TB"};double d=(double)n;int i=0;while(d>=1024&&i<4){d/=1024;i++;}wchar_t b[40];swprintf_s(b,L"%.1f %s",d,u[i]);return b;}
bool isImage(const wstring& p){auto d=p.rfind(L'.');if(d==wstring::npos)return false;for(auto e:{L".jpg",L".jpeg",L".png",L".bmp",L".gif",L".tif",L".tiff",L".webp"})if(!_wcsicmp(p.c_str()+d,e))return true;return false;}
int catOf(const wstring& p){auto d=p.rfind(L'.');if(d==wstring::npos)return 6;wstring e=p.substr(d)+L".";CharLowerW(e.data());
 const wchar_t* k[]={L".doc.docx.pdf.txt.rtf.xls.xlsx.ppt.pptx.odt.md.csv.",L".jpg.jpeg.png.bmp.gif.tif.tiff.webp.heic.",L".mp4.mkv.avi.mov.wmv.webm.",L".mp3.wav.flac.aac.m4a.ogg.wma.",L".zip.rar.7z.tar.gz.iso."};
 for(int i=0;i<5;i++)if(wcsstr(k[i],e.c_str()))return i+1;return 6;}
void thumbnail(IWICImagingFactory* w,File& f,int s){
 IWICBitmapDecoder* d=0;IWICBitmapFrameDecode* fr=0;IWICBitmapScaler* sc=0;IWICFormatConverter* c=0;UINT W=0,H=0;
 if(SUCCEEDED(w->CreateDecoderFromFilename(f.path.c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d))&&SUCCEEDED(d->GetFrame(0,&fr))&&SUCCEEDED(fr->GetSize(&W,&H))&&W&&H){
  UINT tw=W>=H?s:(UINT)((ULONGLONG)W*s/H),th=H>=W?s:(UINT)((ULONGLONG)H*s/W);if(!tw)tw=1;if(!th)th=1;
  if(SUCCEEDED(w->CreateBitmapScaler(&sc))&&SUCCEEDED(sc->Initialize(fr,tw,th,WICBitmapInterpolationModeFant))&&SUCCEEDED(w->CreateFormatConverter(&c))&&SUCCEEDED(c->Initialize(sc,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))){
   f.thumb.assign(s*s,0);size_t o=(size_t)((s-th)/2)*s+(s-tw)/2;if(FAILED(c->CopyPixels(0,s*4,(UINT)((s*s-o)*4),(BYTE*)&f.thumb[o])))f.thumb.clear();}}
 if(c)c->Release();if(sc)sc->Release();if(fr)fr->Release();if(d)d->Release();}
void walk(const wstring& dir,bool skip,ULONGLONG minSize,bool photos,std::map<wstring,ULONGLONG>& out){
 WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)return;
 do{wstring n=f.cFileName;if(n==L"."||n==L"..")continue;DWORD a=f.dwFileAttributes;
  if(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_OFFLINE))continue;
  wstring p=dir+L"\\"+n;
  if(a&FILE_ATTRIBUTE_DIRECTORY){bool sys=false;for(auto s:{L"Windows",L"Program Files",L"Program Files (x86)",L"ProgramData",L"AppData"})if(!_wcsicmp(n.c_str(),s))sys=true;if(!(skip&&sys)&&!(skipDesk&&!_wcsicmp(n.c_str(),L"Desktop")))walk(p,skip,minSize,photos,out);}
  else{ULONGLONG z=((ULONGLONG)f.nFileSizeHigh<<32)|f.nFileSizeLow;if(z>=minSize&&(!photos||isImage(p))){out[p]=z;count++;}}
 }while(!stop&&FindNextFileW(h,&f));FindClose(h);}
bool digest(const wstring& p,std::string& out){
 HANDLE h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,0);if(h==INVALID_HANDLE_VALUE)return false;
 blake3_hasher b;blake3_hasher_init(&b);std::vector<char> buf(1<<20);DWORD r=0;BOOL ok;
 while((ok=ReadFile(h,buf.data(),(DWORD)buf.size(),&r,0))&&r&&!stop)blake3_hasher_update(&b,buf.data(),r);
 CloseHandle(h);if(!ok||stop)return false;out.resize(32);blake3_hasher_finalize(&b,(uint8_t*)out.data(),32);return true;}
bool dhash(IWICImagingFactory* w,const wstring& p,uint64_t& hash){
 IWICBitmapDecoder* d=0;IWICBitmapFrameDecode* fr=0;IWICBitmapScaler* sc=0;IWICFormatConverter* c=0;BYTE px[72];bool ok=false;
 if(SUCCEEDED(w->CreateDecoderFromFilename(p.c_str(),0,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d))&&SUCCEEDED(d->GetFrame(0,&fr))&&
  SUCCEEDED(w->CreateBitmapScaler(&sc))&&SUCCEEDED(sc->Initialize(fr,9,8,WICBitmapInterpolationModeFant))&&SUCCEEDED(w->CreateFormatConverter(&c))&&
  SUCCEEDED(c->Initialize(sc,GUID_WICPixelFormat8bppGray,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(c->CopyPixels(0,9,72,px))){
  hash=0;for(int y=0;y<8;y++)for(int x=0;x<8;x++)hash=(hash<<1)|(px[y*9+x]>px[y*9+x+1]);ok=true;}
 if(c)c->Release();if(sc)sc->Release();if(fr)fr->Release();if(d)d->Release();return ok;}
void scan(std::vector<wstring> dirs,bool photos,bool skip,ULONGLONG minSize,int percent){
 std::map<wstring,ULONGLONG> all;for(auto& r:dirs)walk(r,skip,minSize,photos,all);
 for(auto i=all.begin();i!=all.end();){int bit=catOf(i->first)-1;
  if(photos){const wchar_t* x=wcsrchr(i->first.c_str(),L'.');const wchar_t* k[]={L".jp",L".png",L".bmp",L".gif",L".tif",L".webp"};bit=0;for(int j=0;j<6;j++)if(x&&!_wcsnicmp(x,k[j],wcslen(k[j])))bit=j;}
  if(mask&(1<<bit))++i;else i=all.erase(i);}
 int g=0;count=0;total=(int)all.size();phase=1;t1=GetTickCount64();
 if(!photos){std::map<ULONGLONG,std::vector<wstring>> bySize;for(auto& [p,z]:all)bySize[z].push_back(p);
  for(auto& [z,v]:bySize){if(v.size()<2||stop){count+=(int)v.size();continue;}std::map<std::string,std::vector<wstring>> byHash;
   for(auto& p:v){std::string h;if(digest(p,h))byHash[h].push_back(p);count++;}
   for(auto& [h,s]:byHash)if(s.size()>1){for(auto& p:s)results.push_back({p,z,g});g++;}}}
 else{CoInitializeEx(0,COINIT_MULTITHREADED);IWICImagingFactory* w=0;
  if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&w)))){
   std::vector<std::vector<File>> groups;
   for(auto& [p,z]:all){if(stop)break;File f{p,z,0};count++;if(!dhash(w,p,f.hash))continue;bool hit=false;
    for(auto& v:groups)if((64-std::popcount(v[0].hash^f.hash))*100>=percent*64){f.sim=(64-std::popcount(v[0].hash^f.hash))*100/64;v.push_back(f);hit=true;break;}
    if(!hit)groups.push_back({f});}
   for(auto& v:groups)if(v.size()>1){for(auto& f:v){f.group=g;results.push_back(f);}g++;}
   int n=0;for(auto& f:results){phase=2;if(stop||n++>=2000)break;thumbnail(w,f,S(128));}
   w->Release();}
  CoUninitialize();}
 PostMessageW(win,DONE,0,0);}
const wchar_t* U[3][17]={{L"Remove",L"Lock/unlock",L"File types",L"View details",L"Auto remove",L"Sort",L"Fold/unfold",L"Grid/list",L"Zoom",L"Skip Desktop",L"Selected: ",L"Indexing",L"Comparing",L"Summarizing",L"Elapsed ",L"Remaining ",L"Select/clear group"},
{L"إزالة",L"قفل/فتح",L"الأنواع",L"عرض التفاصيل",L"حذف تلقائي",L"ترتيب",L"طي/توسيع",L"شبكة/قائمة",L"تكبير",L"تجاوز سطح المكتب",L"المحدد: ",L"الفهرسة",L"المقارنة",L"التلخيص",L"المنقضي ",L"المتبقي ",L"تحديد/إلغاء المجموعة"},
{L"削除",L"ロック切替",L"ファイル形式",L"詳細を表示",L"自動削除",L"並べ替え",L"開閉",L"グリッド/一覧",L"拡大",L"デスクトップを除外",L"選択: ",L"索引作成",L"比較",L"集計",L"経過 ",L"残り ",L"グループ選択/解除"}};
enum{REMOVE=300,LOCK,TYPES,DETAILS,AUTO,SORT,FOLD,VIEW,ZOOM,FOLDERS,DESK};
const wchar_t* u(int i){return U[lang][i];}
bool isLocked(const wstring& p){for(auto& l:locked)if(p.size()>l.size()&&p[l.size()]==L'\\'&&!_wcsnicmp(p.c_str(),l.c_str(),l.size()))return true;return false;}
void status(const wstring& s){SetDlgItemTextW(win,1,s.c_str());}
void totals(int* n,double* v){int last=-1,c=0;for(auto& f:results){if(f.group!=last){last=f.group;c=catOf(f.path)-1;n[c]++;}else v[c]+=(double)f.size;}}
void summary(){if(results.empty()){status(count?t(13)+wstring(L"0"):t(11));return;}int n[6]={},g=0;double v[6]={},z=0;totals(n,v);for(int i=0;i<6;i++){g+=n[i];z+=v[i];}status(t(13)+std::to_wstring(g)+L"   •   "+t(14)+human((ULONGLONG)z));}
void sync(){for(int i=0;i<(int)shown.size();i++)results[shown[i]].sel=ListView_GetCheckState(list,i)!=0;
 if(GetDlgItem(win,SIZE_))sizeSel=ComboBox_GetCurSel(GetDlgItem(win,SIZE_));if(GetDlgItem(win,SIM))simSel=ComboBox_GetCurSel(GetDlgItem(win,SIM));
 if(GetDlgItem(win,SKIP)){skipSys=IsDlgButtonChecked(win,SKIP)==BST_CHECKED;skipDesk=IsDlgButtonChecked(win,DESK)==BST_CHECKED;}}
wstring date(FILETIME ft){FILETIME l;SYSTEMTIME s;FileTimeToLocalFileTime(&ft,&l);FileTimeToSystemTime(&l,&s);wchar_t b[32];swprintf_s(b,L"%04d-%02d-%02d %02d:%02d",s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute);return b;}
void fill(){ListView_DeleteAllItems(list);ListView_RemoveAllGroups(list);shown.clear();
 HIMAGELIST il=0;int z=S(zoom),T0=S(128);if(mode==PHOTOS){il=ImageList_Create(z,z,ILC_COLOR32,0,64);HIMAGELIST old=ListView_SetImageList(list,il,grid?LVSIL_NORMAL:LVSIL_SMALL);if(old)ImageList_Destroy(old);if(grid)ListView_SetView(list,LV_VIEW_ICON);}
 int last=-1,cat=0;
 for(int i=0;i<(int)results.size();i++){auto& f=results[i];bool first=f.group!=last;if(first){last=f.group;cat=catOf(f.path);}
  if(mode==FILES&&tab&&cat!=tab)continue;
  if(first){wstring h=L"#"+std::to_wstring(last+1),task=u(16);if(mode==PHOTOS){int m=100;for(int j=i;j<(int)results.size()&&results[j].group==last;j++)if(results[j].sim<m)m=results[j].sim;h+=L"  •  "+std::to_wstring(m)+L"%";}
   LVGROUP g{sizeof(g)};g.mask=LVGF_HEADER|LVGF_GROUPID|LVGF_STATE|LVGF_TASK;g.pszHeader=h.data();g.pszTask=task.data();g.iGroupId=last;g.stateMask=LVGS_COLLAPSIBLE|LVGS_COLLAPSED;g.state=LVGS_COLLAPSIBLE|(folded?LVGS_COLLAPSED:0);ListView_InsertGroup(list,-1,&g);}
  auto k=f.path.rfind(L'\\');wstring name=(isLocked(f.path)?L"🔒 ":L"")+f.path.substr(k+1)+L"  ("+human(f.size)+L")",dir=f.path.substr(0,k),dt=date(f.time);
  int row=(int)shown.size();shown.push_back(i);
  LVITEMW it{};it.mask=LVIF_TEXT|LVIF_GROUPID;it.iItem=row;it.pszText=name.data();it.iGroupId=f.group;
  if(il){it.mask|=LVIF_IMAGE;it.iImage=I_IMAGENONE;
   if(!f.thumb.empty()){BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),z,-z,1,32,BI_RGB};uint32_t* px=0;
    if(HBITMAP bm=CreateDIBSection(0,&bi,DIB_RGB_COLORS,(void**)&px,0,0)){for(int y=0;y<z;y++)for(int x=0;x<z;x++)px[y*z+x]=f.thumb[(y*T0/z)*T0+x*T0/z];it.iImage=ImageList_Add(il,bm,0);DeleteObject(bm);}}}
  ListView_InsertItem(list,&it);ListView_SetItemText(list,row,1,dir.data());ListView_SetItemText(list,row,2,dt.data());ListView_SetCheckState(list,row,f.sel&&!isLocked(f.path));}
 SetTimer(win,2,150,0);RedrawWindow(win,0,0,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);}
HWND make(const wchar_t* cls,const wchar_t* text,DWORD style,int id,int x,int y,int w,int h){
 HWND c=CreateWindowExW(lang==1?WS_EX_LAYOUTRTL:0,cls,text,WS_CHILD|WS_VISIBLE|style,S(x),S(y),S(w),S(h),win,(HMENU)(INT_PTR)id,0,0);SendMessageW(c,WM_SETFONT,(WPARAM)font,1);return c;}
void layout(){RECT rc;GetClientRect(win,&rc);int w=MulDiv(rc.right,96,dpi),h=MulDiv(rc.bottom,96,dpi),top=mode==FILES?192:156,tw=(w-266)/7;
 auto mv=[&](int id,int x,int y,int cx,int cy){if(HWND c=GetDlgItem(win,id))MoveWindow(c,S(x),S(y),S(cx),S(cy),1);};
 mv(1,246,122,w-266,20);mv(4,246,144,w-266,8);for(int i=0;i<7;i++)mv(TAB+i,246+i*tw,156,tw-4,30);
 mv(LIST,246,top,w-266,h-top-90);mv(3,246,top,w-266,h-top-90);mv(2,246,h-86,w-266,22);
 mv(SMART,246,h-56,150,40);mv(DEL,404,h-56,170,40);mv(SORT,582,h-56,120,40);mv(VIEW,582,h-56,120,40);mv(FOLD,710,h-56,120,40);mv(ZOOM,710,h-56,120,40);
 mv(DETAILS,246,h-56,200,40);mv(AUTO,456,h-56,200,40);}
void build(){
 while(HWND c=GetWindow(win,GW_CHILD))DestroyWindow(c);shown.clear();
 SetWindowLongPtrW(win,GWL_EXSTYLE,lang==1?WS_EX_LAYOUTRTL:0);
 const wchar_t* face[]={L"Poppins",L"Tajawal",L"Zen Kaku Gothic New"};
 if(font){DeleteObject(font);DeleteObject(big);}
 auto mk=[&](int px,int wt){return CreateFontW(-S(px),0,0,0,wt,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face[lang]);};
 font=mk(14,400);big=mk(22,700);
 auto btn=[&](const wchar_t* s,int id,int x=0,int y=0,int w=10,int h=10){make(L"BUTTON",s,BS_OWNERDRAW,id,x,y,w,h);};
 for(int i=0;i<4;i++)btn(t(i),FILES+i,12,90+i*52,200,44);
 btn(t(4),ADD,246,20,130,36);btn(t(5),CLR,384,20,130,36);btn(t(busy?10:6),SCAN,522,20,130,36);
 HWND cb=make(L"COMBOBOX",L"",CBS_DROPDOWNLIST,SIZE_,660,24,110,200);for(auto s:{L"≥ 0 KB",L"≥ 100 KB",L"≥ 1 MB",L"≥ 10 MB"})ComboBox_AddString(cb,s);ComboBox_SetCurSel(cb,sizeSel);
 if(mode==PHOTOS){cb=make(L"COMBOBOX",L"",CBS_DROPDOWNLIST,SIM,778,24,80,200);for(auto s:{L"95%",L"90%",L"85%",L"80%"})ComboBox_AddString(cb,s);ComboBox_SetCurSel(cb,simSel);}
 cb=make(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,FOLDERS,246,64,300,300);for(auto& p:roots)ComboBox_AddString(cb,((locked.count(p)?L"🔒 ":L"")+p).c_str());ComboBox_SetCurSel(cb,(int)roots.size()-1);
 btn(u(0),REMOVE,552,64,100,28);btn(u(1),LOCK,658,64,100,28);btn(u(2),TYPES,764,64,100,28);
 Button_SetCheck(make(L"BUTTON",t(9),BS_AUTOCHECKBOX,SKIP,246,96,340,22),skipSys);
 Button_SetCheck(make(L"BUTTON",u(9),BS_AUTOCHECKBOX,DESK,594,96,240,22),skipDesk);
 make(L"STATIC",L"",0,1,246,122,500,20);make(L"STATIC",L"",0,2,246,500,500,22);
 if(busy)make(PROGRESS_CLASSW,L"",0,4,246,144,500,8);
 if(mode==FILES&&!view)for(int i=0;i<7;i++)btn(C[lang][i],TAB+i);
 list=make(WC_LISTVIEWW,L"",LVS_REPORT|WS_BORDER,LIST,246,192,600,300);
 ListView_SetExtendedListViewStyle(list,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
 LVCOLUMNW c{LVCF_TEXT|LVCF_WIDTH};const wchar_t* cols[]={t(15),t(16),L"📅"};int cw[]={300,360,140};for(int i=0;i<3;i++){c.cx=S(cw[i]);c.pszText=(LPWSTR)cols[i];ListView_InsertColumn(list,i,&c);}
 ListView_EnableGroupView(list,TRUE);
 if(view){ShowWindow(list,SW_HIDE);int n[6]={};double v[6]={};totals(n,v);wstring x;for(int i=0;i<6;i++)if(n[i])x+=wstring(C[lang][i+1])+L":   "+std::to_wstring(n[i])+L"   •   "+human((ULONGLONG)v[i])+L"\n\n";
  make(L"STATIC",x.c_str(),0,3,246,192,500,300);btn(u(3),DETAILS);btn(u(4),AUTO);}
 else{btn(t(7),SMART);btn(t(8),DEL);if(mode==FILES){btn(u(5),SORT);btn(u(6),FOLD);}else{btn(u(7),VIEW);btn(u(8),ZOOM);}}
 layout();if(!busy){fill();summary();}}
void addFolder(){BROWSEINFOW b{};b.hwndOwner=win;b.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
 if(auto id=SHBrowseForFolderW(&b)){wchar_t p[MAX_PATH];if(SHGetPathFromIDListW(id,p)){wstring s=p;if(s.back()==L'\\')s.pop_back();roots.push_back(s);build();}CoTaskMemFree(id);}}
void smart(){std::map<int,int> keep,cat;for(int i=0;i<(int)results.size();i++){int g=results[i].group;if(!keep.count(g)){keep[g]=i;cat[g]=catOf(results[i].path);}else if(isLocked(results[i].path)&&!isLocked(results[keep[g]].path))keep[g]=i;}
 for(int i=0;i<(int)results.size();i++){auto& f=results[i];if(mode==PHOTOS||!tab||cat[f.group]==tab)f.sel=i!=keep[f.group]&&!isLocked(f.path);}}
void recycle(){
 std::map<int,bool> kept;for(auto& f:results)if(!f.sel||isLocked(f.path))kept[f.group]=true;
 int n=0;ULONGLONG z=0;wstring from;for(auto& f:results)if(f.sel&&!isLocked(f.path)&&kept[f.group]){from+=f.path+L'\0';n++;z+=f.size;}
 if(!n||MessageBoxW(win,(wstring(t(17))+L"\n\n"+std::to_wstring(n)+L"  •  "+human(z)).c_str(),L"Tavrynexo",MB_YESNO|MB_ICONWARNING|(lang==1?MB_RTLREADING|MB_RIGHT:0))!=IDYES)return;
 from+=L'\0';SHFILEOPSTRUCTW op{};op.hwnd=win;op.wFunc=FO_DELETE;op.pFrom=from.c_str();op.fFlags=FOF_ALLOWUNDO|FOF_WANTNUKEWARNING|FOF_NOCONFIRMATION;SHFileOperationW(&op);
 std::map<int,int> left;for(auto& f:results)if(GetFileAttributesW(f.path.c_str())!=INVALID_FILE_ATTRIBUTES)left[f.group]++;
 std::erase_if(results,[&](const File& f){return left[f.group]<2||GetFileAttributesW(f.path.c_str())==INVALID_FILE_ATTRIBUTES;});view=false;build();}
void types(){const wchar_t* k[]={L"JPG",L"PNG",L"BMP",L"GIF",L"TIFF",L"WEBP"};HMENU m=CreatePopupMenu();
 for(int i=0;i<6;i++)AppendMenuW(m,MF_STRING|((mask>>i&1)?MF_CHECKED:0),i+1,mode==FILES?C[lang][i+1]:k[i]);
 POINT p;GetCursorPos(&p);int c=TrackPopupMenu(m,TPM_RETURNCMD,p.x,p.y,0,win,0);DestroyMenu(m);if(c)mask^=1<<(c-1);}
void sortResults(){std::map<int,double> key;std::map<int,wstring> name;for(auto& f:results){if(sortBy==1)key[f.group]-=(double)f.size;else if(sortBy==2){if(!name.count(f.group))name[f.group]=f.path.substr(f.path.rfind(L'\\')+1);}else if(sortBy==3)key[f.group]-=1;}
 std::stable_sort(results.begin(),results.end(),[&](const File& a,const File& b){if(sortBy==2){int c=_wcsicmp(name[a.group].c_str(),name[b.group].c_str());if(c)return c<0;}else if(key[a.group]!=key[b.group])return key[a.group]<key[b.group];return a.group<b.group;});}
void command(int id){
 if(id==SCAN){if(busy){stop=true;return;}if(roots.empty()){addFolder();return;}
  sync();ULONGLONG sizes[]={0,102400,1048576,10485760};int pct[]={95,90,85,80};
  results.clear();shown.clear();view=false;count=0;total=0;phase=0;t0=GetTickCount64();stop=false;busy=true;build();SetTimer(win,1,300,0);
  if(worker.joinable())worker.join();
  worker=std::thread(scan,roots,mode==PHOTOS,skipSys,sizes[sizeSel],pct[simSel]);return;}
 if(busy)return;
 sync();int k=ComboBox_GetCurSel(GetDlgItem(win,FOLDERS));
 if(id>=TAB&&id<TAB+7){tab=id-TAB;fill();return;}
 if(id==FILES||id==PHOTOS){mode=id;tab=0;mask=127;view=false;results.clear();count=0;}
 else if(id==LANG)lang=(lang+1)%3;
 else if(id==ABOUT){MessageBoxW(win,ABOUTTXT[lang],t(3),lang==1?MB_RTLREADING|MB_RIGHT:0);return;}
 else if(id==ADD){addFolder();return;}
 else if(id==CLR){roots.clear();locked.clear();results.clear();view=false;count=0;}
 else if(id==REMOVE&&k>=0){locked.erase(roots[k]);roots.erase(roots.begin()+k);}
 else if(id==LOCK&&k>=0){if(!locked.erase(roots[k]))locked.insert(roots[k]);}
 else if(id==TYPES){types();return;}
 else if(id==DETAILS)view=false;
 else if(id==AUTO){tab=0;smart();recycle();return;}
 else if(id==SMART){smart();fill();return;}
 else if(id==DEL){recycle();return;}
 else if(id==SORT){sortBy=(sortBy+1)%4;if(!sortBy)std::stable_sort(results.begin(),results.end(),[](const File& a,const File& b){return a.group<b.group;});else sortResults();fill();return;}
 else if(id==FOLD){folded=!folded;fill();return;}
 else if(id==VIEW)grid=!grid;
 else if(id==ZOOM)zoom=zoom==64?96:zoom==96?128:64;
 else return;
 build();}
void progress(){auto mmss=[](ULONGLONG ms){wchar_t b[16];swprintf_s(b,L"%02llu:%02llu",ms/60000,ms/1000%60);return wstring(b);};
 int p=phase,n=count,all=total;ULONGLONG now=GetTickCount64();wstring x=wstring(u(11+p))+L" ("+std::to_wstring(p+1)+L"/3)  •  "+t(12)+std::to_wstring(n)+L"  •  "+u(14)+mmss(now-t0);
 if(p==1&&n&&all>=n)x+=wstring(L"  •  ")+u(15)+mmss((now-t1)*(all-n)/n);
 status(x);SendDlgItemMessageW(win,4,PBM_SETPOS,p==2?100:p==1&&all?n*100/all:0,0);}
void selected(){if(busy)return;sync();int n=0;ULONGLONG z=0;for(auto& f:results)if(f.sel){n++;z+=f.size;}SetDlgItemTextW(win,2,(u(10)+std::to_wstring(n)+L"  •  "+human(z)).c_str());}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_COMMAND:if(HIWORD(w)==BN_CLICKED)command(LOWORD(w));return 0;
 case WM_SIZE:if(list)layout();return 0;
 case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={S(900),S(600)};return 0;
 case WM_TIMER:if(w==1)progress();else{KillTimer(h,2);selected();}return 0;
 case WM_NOTIFY:{auto n=(NMHDR*)l;if(n->idFrom!=LIST||busy)break;
  if(n->code==LVN_ITEMCHANGED)SetTimer(h,2,150,0);
  if(n->code==LVN_LINKCLICK){int g=((NMLVLINK*)l)->iSubItem;sync();bool any=false,first=true;for(auto& f:results)if(f.group==g&&f.sel)any=true;
   for(auto& f:results)if(f.group==g){f.sel=!any&&!first&&!isLocked(f.path);first=false;}fill();}
  break;}
 case DONE:worker.join();busy=false;KillTimer(h,1);for(auto& f:results){WIN32_FILE_ATTRIBUTE_DATA d{};if(GetFileAttributesExW(f.path.c_str(),GetFileExInfoStandard,&d))f.time=d.ftLastWriteTime;}view=!results.empty();build();return 0;
 case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:{static HBRUSH b=CreateSolidBrush(RGB(253,248,243));SetBkMode((HDC)w,TRANSPARENT);return (LRESULT)b;}
 case WM_PAINT:{PAINTSTRUCT p;HDC d=BeginPaint(h,&p);RECT r;GetClientRect(h,&r);r.right=S(224);HBRUSH b=CreateSolidBrush(RGB(54,32,61));FillRect(d,&r,b);DeleteObject(b);
  SelectObject(d,big);SetBkMode(d,TRANSPARENT);SetTextColor(d,RGB(255,255,255));RECT n{S(12),S(20),S(212),S(84)};DrawTextW(d,L"Tavrynexo\nDup Cleaner",-1,&n,DT_CENTER);
  if(mode==FILES&&!busy){double v[6]={},sum=0;int last=-1,c=0;for(auto& f:results){if(f.group!=last){last=f.group;c=catOf(f.path)-1;}else{v[c]+=(double)f.size;sum+=(double)f.size;}}
   if(sum>0){SelectObject(d,GetStockObject(NULL_PEN));SelectObject(d,GetStockObject(DC_BRUSH));SelectObject(d,font);int x=S(112),y=S(372),R=S(62),in=S(42);double a=0;
    for(int i=0;i<6;i++){if(v[i]<=0)continue;double q=v[i]/sum,e=a+q*6.283185307;SetDCBrushColor(d,COL[i]);
     if(q>.999)Ellipse(d,x-R,y-R,x+R,y+R);else if(q>.004)Pie(d,x-R,y-R,x+R,y+R,x+(int)(1000*cos(a)),y-(int)(1000*sin(a)),x+(int)(1000*cos(e)),y-(int)(1000*sin(e)));a=e;}
    SetDCBrushColor(d,RGB(54,32,61));Ellipse(d,x-in,y-in,x+in,y+in);
    UINT rtl=lang==1?DT_RTLREADING:0;RECT m{x-in,y-S(10),x+in,y+S(12)};wstring total=human((ULONGLONG)sum);DrawTextW(d,total.c_str(),-1,&m,DT_CENTER|DT_SINGLELINE);
    int ly=S(442);for(int i=0;i<6;i++){if(v[i]<=0)continue;SetDCBrushColor(d,COL[i]);Rectangle(d,S(16),ly+S(4),S(28),ly+S(16));
     RECT q{S(36),ly,S(216),ly+S(20)};wstring line=wstring(C[lang][i+1])+L"  "+human((ULONGLONG)v[i]);DrawTextW(d,line.c_str(),-1,&q,DT_SINGLELINE|rtl);ly+=S(19);}}}EndPaint(h,&p);return 0;}
 case WM_DRAWITEM:{auto d=(DRAWITEMSTRUCT*)l;int id=d->CtlID;bool side=id<=ABOUT,on=id==mode||id==SCAN||id==DEL||id==TAB+tab;
  HBRUSH b=CreateSolidBrush(on?RGB(226,88,62):side?RGB(78,50,86):RGB(242,230,220));FillRect(d->hDC,&d->rcItem,b);DeleteObject(b);
  wchar_t s[100];GetWindowTextW(d->hwndItem,s,100);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,on||side?RGB(255,255,255):RGB(54,32,61));SelectObject(d->hDC,font);
  DrawTextW(d->hDC,s,-1,&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE|(lang==1?DT_RTLREADING:0));if(d->itemState&ODS_FOCUS)DrawFocusRect(d->hDC,&d->rcItem);return TRUE;}
 case WM_DESTROY:stop=true;if(worker.joinable())worker.join();PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR,int show){
 SetProcessDPIAware();CoInitialize(0);HDC dc=GetDC(0);dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(0,dc);
 INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES|ICC_PROGRESS_CLASS};InitCommonControlsEx(&ic);
 wchar_t exe[MAX_PATH];GetModuleFileNameW(0,exe,MAX_PATH);wstring dir=exe;dir.resize(dir.rfind(L'\\'));
 for(auto f:{L"Poppins-Regular.ttf",L"Tajawal-Regular.ttf",L"ZenKakuGothicNew-Regular.ttf"})AddFontResourceExW((dir+L"\\fonts\\"+f).c_str(),FR_PRIVATE,0);
 LANGID u=PRIMARYLANGID(GetUserDefaultUILanguage());lang=u==LANG_ARABIC?1:u==LANG_JAPANESE?2:0;
 WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=hi;c.lpszClassName=L"TvxDup";c.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));c.hCursor=LoadCursor(0,IDC_ARROW);c.hbrBackground=CreateSolidBrush(RGB(253,248,243));RegisterClassW(&c);
 win=CreateWindowW(c.lpszClassName,L"Tavrynexo Dup Cleaner",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,S(1080),S(720),0,0,hi,0);
 build();ShowWindow(win,show);MSG m;while(GetMessageW(&m,0,0,0)){if(!IsDialogMessageW(win,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}return 0;}
