#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <map>
#include <winsock2.h>
#include <windows.h>
using namespace std;

// Keep this packed layout exactly as used by the existing vehicle1.dat.
#pragma pack(push, 1)
struct Vehicle {
    char vehicle_no[20]; char company[40]; char model[40]; char type[20];
    float charge; char image_name[100]; int status;
};
#pragma pack(pop)

// Keep natural alignment and field order: compatible with the old Customer class.
struct Customer { char name[20]; int cust_id; char cust_contact[15]; };

// New file format used only by rental1.dat.
struct Rental { int rental_id; int customer_id; char vehicle_no[20]; float rent_charge; int status; };

const string ADD_PASSWORD = "aditya2009";
const string DELETE_PASSWORD = "atharv2009";
const char* VEHICLE_FILE = "../3data/vehicle1.dat";
const char* VEHICLE_TEMP = "../3data/vehicle1.tmp";
const char* CUSTOMER_FILE = "../3data/customer1.dat";
const char* CUSTOMER_TEMP = "../3data/customer1.tmp";
const char* RENTAL_FILE = "../3data/rental1.dat";
const char* RENTAL_TEMP = "../3data/rental1.tmp";
const char* IMAGE_FOLDER = "../3data/images/";

string lowerCase(string s) { for (size_t i=0;i<s.size();i++) s[i]=(char)tolower((unsigned char)s[i]); return s; }
string trim(string s) {
    while(!s.empty() && (s[0]==' '||s[0]=='\r'||s[0]=='\n'||s[0]=='\t')) s.erase(0,1);
    while(!s.empty() && (s.back()==' '||s.back()=='\r'||s.back()=='\n'||s.back()=='\t')) s.erase(s.size()-1,1);
    return s;
}
string htmlEscape(const string& s) {
    string o; for(size_t i=0;i<s.size();i++) {
        if(s[i]=='&') o+="&amp;"; else if(s[i]=='<') o+="&lt;"; else if(s[i]=='>') o+="&gt;";
        else if(s[i]=='\"') o+="&quot;"; else if(s[i]=='\'') o+="&#39;"; else o+=s[i];
    } return o;
}
void replaceText(string& p,const string& a,const string& b) { size_t x=p.find(a); if(x!=string::npos) p.replace(x,a.size(),b); }
string readFile(const string& path) { ifstream f(path.c_str(),ios::binary); if(!f)return ""; stringstream b; b<<f.rdbuf(); return b.str(); }
void sendResponse(SOCKET c,const string& status,const string& type,const string& body) {
    string h="HTTP/1.1 "+status+"\r\nContent-Type: "+type+"\r\nContent-Length: "+to_string(body.size())+"\r\nConnection: close\r\n\r\n";
    string r=h+body; size_t sent=0; while(sent<r.size()){int n=send(c,r.c_str()+sent,(int)(r.size()-sent),0); if(n<=0)break; sent+=n;}
}
void sendMessage(SOCKET c,const string& title,const string& msg,const string& back="/") {
    string p="<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>"+htmlEscape(title)+"</title><link rel='stylesheet' href='/style.css'></head><body><div class='message-card'><h1>"+htmlEscape(title)+"</h1><p>"+htmlEscape(msg)+"</p><a class='back-link' href='"+back+"'>Go Back</a></div></body></html>";
    sendResponse(c,"200 OK","text/html; charset=utf-8",p);
}
string urlDecode(const string& s) { string o; for(size_t i=0;i<s.size();i++){if(s[i]=='+')o+=' ';else if(s[i]=='%'&&i+2<s.size()){char h[3]={s[i+1],s[i+2],0};o+=(char)strtol(h,NULL,16);i+=2;}else o+=s[i];}return o; }
map<string,string> parseUrlEncoded(const string& d) {
    map<string,string> f; size_t st=0; while(st<d.size()){size_t en=d.find('&',st);if(en==string::npos)en=d.size();string part=d.substr(st,en-st);size_t eq=part.find('=');if(eq!=string::npos)f[urlDecode(part.substr(0,eq))]=urlDecode(part.substr(eq+1));st=en+1;}return f;
}
string getPartValue(const string& h,const string& key) { size_t p=h.find(key+"=\"");if(p==string::npos)return "";p+=key.size()+2;size_t e=h.find('"',p);return e==string::npos?"":h.substr(p,e-p); }
bool parseMultipart(const string& body,const string& ct,map<string,string>& fields,string& fileData,string& ext) {
    size_t bp=ct.find("boundary=");if(bp==string::npos)return false;string boundary=trim(ct.substr(bp+9));
    if(!boundary.empty()&&boundary[0]=='"'){boundary.erase(0,1);size_t q=boundary.find('"');if(q!=string::npos)boundary.erase(q);}
    string mark="--"+boundary;size_t pos=body.find(mark);if(pos==string::npos)return false;
    while(pos!=string::npos){pos+=mark.size();if(body.compare(pos,2,"--")==0)break;if(body.compare(pos,2,"\r\n")==0)pos+=2;
        size_t he=body.find("\r\n\r\n",pos);if(he==string::npos)break;string ph=body.substr(pos,he-pos);size_t ds=he+4;size_t nx=body.find("\r\n"+mark,ds);if(nx==string::npos)break;
        string val=body.substr(ds,nx-ds), name=getPartValue(ph,"name"), fn=getPartValue(ph,"filename");
        if(name=="vehicle_image"&&!fn.empty()){size_t dot=fn.find_last_of('.');if(dot!=string::npos)ext=lowerCase(fn.substr(dot));fileData=val;}else fields[name]=val;
        pos=nx+2;
    } return true;
}
bool safeText(const string& s,size_t maxLen) { if(s.empty()||s.size()>=maxLen)return false;for(size_t i=0;i<s.size();i++)if((unsigned char)s[i]<32)return false;return true; }
bool validVehicleNumber(const string& s) { if(!safeText(s,20))return false;for(size_t i=0;i<s.size();i++)if(!isalnum((unsigned char)s[i]))return false;return true; }
bool validImageExtension(const string& e) { return e==".jpg"||e==".jpeg"||e==".png"||e==".webp"; }
bool getCharge(const string& s,float& v) { if(s.empty())return false;char* end;double n=strtod(s.c_str(),&end);if(*end||n<=0||n>10000000)return false;v=(float)n;return true; }

int countVehicles(int filter) { ifstream f(VEHICLE_FILE,ios::binary);Vehicle v;int n=0;while(f.read((char*)&v,sizeof(v)))if(filter==-1||v.status==filter)n++;return n; }
int countCustomers() { ifstream f(CUSTOMER_FILE,ios::binary);Customer c;int n=0;while(f.read((char*)&c,sizeof(c)))n++;return n; }
bool findCustomer(int id,Customer& out) { ifstream f(CUSTOMER_FILE,ios::binary);Customer c;while(f.read((char*)&c,sizeof(c)))if(c.cust_id==id){out=c;return true;}return false; }
bool findVehicle(const string& no,Vehicle& out) { ifstream f(VEHICLE_FILE,ios::binary);Vehicle v;while(f.read((char*)&v,sizeof(v)))if(lowerCase(v.vehicle_no)==lowerCase(no)){out=v;return true;}return false; }
bool vehicleExists(const string& no) { Vehicle v;return findVehicle(no,v); }
int nextCustomerID() { ifstream f(CUSTOMER_FILE,ios::binary);Customer c;int id=0;while(f.read((char*)&c,sizeof(c)))if(c.cust_id>id)id=c.cust_id;return id+1; }
int nextRentalID() { ifstream f(RENTAL_FILE,ios::binary);Rental r;int id=0;while(f.read((char*)&r,sizeof(r)))if(r.rental_id>id)id=r.rental_id;return id+1; }
bool activeRentalForVehicle(const string& no) { ifstream f(RENTAL_FILE,ios::binary);Rental r;while(f.read((char*)&r,sizeof(r)))if(r.status==1&&lowerCase(r.vehicle_no)==lowerCase(no))return true;return false; }
bool activeRentalForCustomer(int id) { ifstream f(RENTAL_FILE,ios::binary);Rental r;while(f.read((char*)&r,sizeof(r)))if(r.status==1&&r.customer_id==id)return true;return false; }

bool saveImage(const string& name,const string& data) { ofstream f((string(IMAGE_FOLDER)+name).c_str(),ios::binary);if(!f)return false;f.write(data.data(),data.size());return f.good(); }
bool addVehicle(const string& body,const string& ct) {
    map<string,string> f;string img,ext;if(!parseMultipart(body,ct,f,img,ext))return false;
    string no=f["vehicle_no"],co=f["company"],mo=f["model"],ty=f["type"];float charge;
    if(f["admin_password"]!=ADD_PASSWORD||!validVehicleNumber(no)||!safeText(co,40)||!safeText(mo,40)||!safeText(ty,20)||!getCharge(f["charge"],charge)||img.empty()||!validImageExtension(ext))return false;
    if(ty!="Car"&&ty!="Bike"&&ty!="Scooter")return false;if(vehicleExists(no))return false;
    Vehicle v;memset(&v,0,sizeof(v));strcpy(v.vehicle_no,no.c_str());strcpy(v.company,co.c_str());strcpy(v.model,mo.c_str());strcpy(v.type,ty.c_str());v.charge=charge;v.status=0;
    string imageName=no+ext;strcpy(v.image_name,imageName.c_str());if(!saveImage(imageName,img))return false;
    ofstream out(VEHICLE_FILE,ios::binary|ios::app);if(!out){DeleteFileA((string(IMAGE_FOLDER)+imageName).c_str());return false;}out.write((char*)&v,sizeof(v));return out.good();
}
bool rewriteVehicles(const string& target,const Vehicle* updated,bool remove) {
    ifstream in(VEHICLE_FILE,ios::binary);if(!in)return false;ofstream out(VEHICLE_TEMP,ios::binary);if(!out)return false;Vehicle v;bool found=false;string oldImage;
    while(in.read((char*)&v,sizeof(v))){if(lowerCase(v.vehicle_no)==lowerCase(target)){found=true;oldImage=v.image_name;if(remove)continue;out.write((char*)updated,sizeof(Vehicle));}else out.write((char*)&v,sizeof(v));}
    in.close();out.close();if(!found||!out.good()){DeleteFileA(VEHICLE_TEMP);return false;}if(!MoveFileExA(VEHICLE_TEMP,VEHICLE_FILE,MOVEFILE_REPLACE_EXISTING)){DeleteFileA(VEHICLE_TEMP);return false;}if(remove&&!oldImage.empty())DeleteFileA((string(IMAGE_FOLDER)+oldImage).c_str());return true;
}
bool editVehicle(const string& body,const string& ct) {
    map<string,string> f;string img,ext;if(!parseMultipart(body,ct,f,img,ext))return false;string no=f["original_vehicle_no"],co=f["company"],mo=f["model"],ty=f["type"];float charge;
    if(!validVehicleNumber(no)||!safeText(co,40)||!safeText(mo,40)||!safeText(ty,20)||!getCharge(f["charge"],charge))return false;
    if(ty!="Car"&&ty!="Bike"&&ty!="Scooter")return false;Vehicle v;if(!findVehicle(no,v))return false;string old=v.image_name;
    strcpy(v.company,co.c_str());strcpy(v.model,mo.c_str());strcpy(v.type,ty.c_str());v.charge=charge;
    if(!img.empty()){if(!validImageExtension(ext))return false;string ni=no+ext;if(!saveImage(ni,img))return false;strcpy(v.image_name,ni.c_str());}
    if(!rewriteVehicles(no,&v,false))return false;if(!img.empty()&&old!=v.image_name)DeleteFileA((string(IMAGE_FOLDER)+old).c_str());return true;
}
bool deleteVehicle(const string& no) { if(activeRentalForVehicle(no))return false;return rewriteVehicles(no,NULL,true); }
bool updateVehicleStatus(const string& no,int status) { if(status!=0&&status!=1)return false;Vehicle v;if(!findVehicle(no,v))return false;if(status==0&&activeRentalForVehicle(no))return false;v.status=status;return rewriteVehicles(no,&v,false); }

bool addCustomer(const string& name,const string& contact) {
    if(!safeText(name,20)||!safeText(contact,15))return false;for(size_t i=0;i<contact.size();i++)if(!isdigit((unsigned char)contact[i]))return false;
    Customer c;memset(&c,0,sizeof(c));strcpy(c.name,name.c_str());strcpy(c.cust_contact,contact.c_str());c.cust_id=nextCustomerID();
    ofstream f(CUSTOMER_FILE,ios::binary|ios::app);if(!f)return false;f.write((char*)&c,sizeof(c));return f.good();
}
bool rewriteCustomers(int id,const Customer* updated,bool remove) {
    ifstream in(CUSTOMER_FILE,ios::binary);if(!in)return false;ofstream out(CUSTOMER_TEMP,ios::binary);if(!out)return false;Customer c;bool found=false;
    while(in.read((char*)&c,sizeof(c))){if(c.cust_id==id){found=true;if(remove)continue;out.write((char*)updated,sizeof(Customer));}else out.write((char*)&c,sizeof(Customer));}
    in.close();out.close();if(!found||!out.good()){DeleteFileA(CUSTOMER_TEMP);return false;}if(!MoveFileExA(CUSTOMER_TEMP,CUSTOMER_FILE,MOVEFILE_REPLACE_EXISTING)){DeleteFileA(CUSTOMER_TEMP);return false;}return true;
}
bool editCustomer(int id,const string& name,const string& contact) {
    if(!safeText(name,20)||!safeText(contact,15))return false;for(size_t i=0;i<contact.size();i++)if(!isdigit((unsigned char)contact[i]))return false;
    Customer c;if(!findCustomer(id,c))return false;strcpy(c.name,name.c_str());strcpy(c.cust_contact,contact.c_str());return rewriteCustomers(id,&c,false);
}
bool deleteCustomer(int id) { if(activeRentalForCustomer(id))return false;return rewriteCustomers(id,NULL,true); }

bool rentVehicle(int cid,const string& no) {
    Customer c;if(!findCustomer(cid,c))return false;Vehicle v;if(!findVehicle(no,v)||v.status!=0||activeRentalForVehicle(no))return false;
    Rental r;memset(&r,0,sizeof(r));r.rental_id=nextRentalID();r.customer_id=cid;strcpy(r.vehicle_no,no.c_str());r.rent_charge=v.charge;r.status=1;
    ofstream f(RENTAL_FILE,ios::binary|ios::app);if(!f)return false;f.write((char*)&r,sizeof(r));if(!f.good())return false;
    v.status=1;if(!rewriteVehicles(no,&v,false))return false;return true;
}
bool returnRental(int id) {
    ifstream in(RENTAL_FILE,ios::binary);if(!in)return false;Rental target,r;bool found=false;while(in.read((char*)&r,sizeof(r)))if(r.rental_id==id&&r.status==1){target=r;found=true;break;}in.close();if(!found)return false;
    ifstream src(RENTAL_FILE,ios::binary);ofstream out(RENTAL_TEMP,ios::binary);if(!src||!out)return false;bool changed=false;
    while(src.read((char*)&r,sizeof(r))){if(r.rental_id==id&&r.status==1){r.status=0;changed=true;}out.write((char*)&r,sizeof(r));}
    src.close();out.close();if(!changed||!out.good()){DeleteFileA(RENTAL_TEMP);return false;}if(!MoveFileExA(RENTAL_TEMP,RENTAL_FILE,MOVEFILE_REPLACE_EXISTING)){DeleteFileA(RENTAL_TEMP);return false;}
    Vehicle v;if(findVehicle(target.vehicle_no,v)){v.status=0;rewriteVehicles(target.vehicle_no,&v,false);}return true;
}

string getCustomerRows(const string& search) {
    ifstream f(CUSTOMER_FILE,ios::binary);Customer c;string rows,term=lowerCase(search);
    while(f.read((char*)&c,sizeof(c))){string joined=lowerCase(string(c.name)+" "+to_string(c.cust_id)+" "+c.cust_contact);if(!term.empty()&&joined.find(term)==string::npos)continue;
        rows+="<tr><td>"+to_string(c.cust_id)+"</td><td>"+htmlEscape(c.name)+"</td><td>"+htmlEscape(c.cust_contact)+"</td><td class='action-cell'>";
        rows+="<details><summary class='edit-summary'>Edit</summary><form class='edit-form' action='/edit-customer' method='POST'><input type='hidden' name='customer_id' value='"+to_string(c.cust_id)+"'><label>Name</label><input name='name' maxlength='19' required value='"+htmlEscape(c.name)+"'><label>Contact</label><input name='contact' maxlength='14' required value='"+htmlEscape(c.cust_contact)+"'><button type='submit'>Save Changes</button></form></details>";
        rows+="<details><summary class='delete-summary'>Delete</summary><form class='delete-form' action='/delete-customer' method='POST'><input type='hidden' name='customer_id' value='"+to_string(c.cust_id)+"'><label>Delete Password</label><input type='password' name='admin_password' required><button class='danger-button' type='submit'>Confirm Delete</button></form></details></td></tr>";
    }if(rows.empty())rows="<tr><td colspan='4'>No customers found.</td></tr>";return rows;
}
string getVehicleRows(const string& search) {
    ifstream f(VEHICLE_FILE,ios::binary);Vehicle v;string rows,term=lowerCase(search);
    while(f.read((char*)&v,sizeof(v))){string joined=lowerCase(string(v.vehicle_no)+" "+v.company+" "+v.model);if(!term.empty()&&joined.find(term)==string::npos)continue;
        rows+="<tr><td><img class='vehicle-image' src='/images/"+htmlEscape(v.image_name)+"' alt='Vehicle'></td><td>"+htmlEscape(v.vehicle_no)+"</td><td>"+htmlEscape(v.company)+"</td><td>"+htmlEscape(v.model)+"</td><td>"+htmlEscape(v.type)+"</td>";
        stringstream price;price<<v.charge;rows+="<td>"+price.str()+"</td><td>";
        rows+=v.status==0?"<span class='available'>Available</span>":"<span class='rented'>Rented</span>";
        rows+="<form class='small-form' action='/update-status' method='POST'><input type='hidden' name='vehicle_no' value='"+htmlEscape(v.vehicle_no)+"'><select name='status'><option value='0'"+(v.status==0?string(" selected"):string(""))+">Available</option><option value='1'"+(v.status==1?string(" selected"):string(""))+">Rented</option></select><button type='submit'>Update</button></form></td><td class='action-cell'>";
        rows+="<details><summary class='edit-summary'>Edit</summary><form class='edit-form' action='/edit-vehicle' method='POST' enctype='multipart/form-data'><input type='hidden' name='original_vehicle_no' value='"+htmlEscape(v.vehicle_no)+"'><label>Company</label><input name='company' maxlength='39' required value='"+htmlEscape(v.company)+"'><label>Model</label><input name='model' maxlength='39' required value='"+htmlEscape(v.model)+"'><label>Type</label><select name='type'><option"+(string(v.type)=="Car"?" selected":"")+">Car</option><option"+(string(v.type)=="Bike"?" selected":"")+">Bike</option><option"+(string(v.type)=="Scooter"?" selected":"")+">Scooter</option></select><label>Charge per day</label><input type='number' min='1' step='0.01' name='charge' required value='"+price.str()+"'><label>New Image (optional)</label><input type='file' name='vehicle_image' accept='.jpg,.jpeg,.png,.webp'><button type='submit'>Save Changes</button></form></details>";
        rows+="<details><summary class='delete-summary'>Delete</summary><form class='delete-form' action='/delete-vehicle' method='POST'><input type='hidden' name='vehicle_no' value='"+htmlEscape(v.vehicle_no)+"'><label>Delete Password</label><input type='password' name='admin_password' required><button class='danger-button' type='submit'>Confirm Delete</button></form></details></td></tr>";
    }if(rows.empty())rows="<tr><td colspan='8'>No vehicles found.</td></tr>";return rows;
}
string customerName(int id) { Customer c;return findCustomer(id,c)?string(c.name):"Unknown Customer"; }
string getDashboardRows() {
    ifstream f(VEHICLE_FILE,ios::binary);Vehicle v;string rows;while(f.read((char*)&v,sizeof(v))){string who="—";ifstream rf(RENTAL_FILE,ios::binary);Rental r;while(rf.read((char*)&r,sizeof(r)))if(r.status==1&&lowerCase(r.vehicle_no)==lowerCase(v.vehicle_no)){who=customerName(r.customer_id);break;}
        rows+="<tr><td>"+htmlEscape(string(v.company)+" "+v.model)+"</td><td>"+htmlEscape(who)+"</td><td>"+(v.status==0?"<span class='available'>Available</span>":"<span class='rented'>Rented</span>")+"</td></tr>";
    }return rows;
}
string getRentalRows(bool activeOnly) {
    ifstream f(RENTAL_FILE,ios::binary);Rental r;string rows;while(f.read((char*)&r,sizeof(r))){if(activeOnly&&r.status!=1)continue;stringstream charge;charge<<r.rent_charge;
        rows+="<tr><td>"+to_string(r.rental_id)+"</td><td>"+to_string(r.customer_id)+" - "+htmlEscape(customerName(r.customer_id))+"</td><td>"+htmlEscape(r.vehicle_no)+"</td><td>"+charge.str()+"</td><td>"+(r.status==1?"<span class='rented'>Rented</span>":"<span class='available'>Returned</span>")+"</td>";
        if(activeOnly)rows+="<td><form action='/return-vehicle' method='POST'><input type='hidden' name='rental_id' value='"+to_string(r.rental_id)+"'><button type='submit'>Return Vehicle</button></form></td>";
        rows+="</tr>";
    }if(rows.empty())rows=activeOnly?"<tr><td colspan='6'>No active rentals.</td></tr>":"<tr><td colspan='5'>No rental records found.</td></tr>";return rows;
}
string getCustomerOptions() { ifstream f(CUSTOMER_FILE,ios::binary);Customer c;string o;while(f.read((char*)&c,sizeof(c)))o+="<option value='"+to_string(c.cust_id)+"'>"+to_string(c.cust_id)+" - "+htmlEscape(c.name)+"</option>";return o; }
string getAvailableVehicleOptions() { ifstream f(VEHICLE_FILE,ios::binary);Vehicle v;string o;while(f.read((char*)&v,sizeof(v)))if(v.status==0)o+="<option value='"+htmlEscape(v.vehicle_no)+"'>"+htmlEscape(string(v.vehicle_no)+" - "+v.company+" "+v.model)+"</option>";return o; }
string getRentedVehicleOptions() { ifstream f(RENTAL_FILE,ios::binary);Rental r;string o;while(f.read((char*)&r,sizeof(r)))if(r.status==1)o+="<option value='"+to_string(r.rental_id)+"'>Rental #"+to_string(r.rental_id)+" - "+htmlEscape(r.vehicle_no)+" - "+htmlEscape(customerName(r.customer_id))+"</option>";return o; }

string loadPage(const string& path) { return readFile(path); }
string dashboardPage() { string p=loadPage("../1frontend/index.html");if(p.empty())return "";replaceText(p,"<!-- TOTAL_VEHICLES -->0",to_string(countVehicles(-1)));replaceText(p,"<!-- AVAILABLE_VEHICLES -->0",to_string(countVehicles(0)));replaceText(p,"<!-- RENTED_VEHICLES -->0",to_string(countVehicles(1)));replaceText(p,"<!-- TOTAL_CUSTOMERS -->0",to_string(countCustomers()));replaceText(p,"<!-- DASHBOARD_VEHICLE_ROWS -->",getDashboardRows());return p; }

void handleRequest(SOCKET client) {
    string req;char buf[8192];size_t he=string::npos;
    while(he==string::npos){int n=recv(client,buf,sizeof(buf),0);if(n<=0)return;req.append(buf,n);he=req.find("\r\n\r\n");if(req.size()>20000)return;}
    string headers=req.substr(0,he+4),line=req.substr(0,req.find("\r\n"));stringstream ls(line);string method,fullPath,version;ls>>method>>fullPath>>version;
    string path=fullPath,query;size_t q=fullPath.find('?');if(q!=string::npos){path=fullPath.substr(0,q);query=fullPath.substr(q+1);}
    string ct;size_t cp=headers.find("Content-Type:");if(cp!=string::npos){size_t s=cp+13,e=headers.find("\r\n",s);ct=trim(headers.substr(s,e-s));}
    size_t len=0,lp=headers.find("Content-Length:");if(lp!=string::npos){size_t s=lp+15,e=headers.find("\r\n",s);len=(size_t)atoi(headers.substr(s,e-s).c_str());}
    if(len>8*1024*1024){sendResponse(client,"413 Payload Too Large","text/plain","File too large.");return;}
    string body=req.substr(he+4);while(body.size()<len){int n=recv(client,buf,sizeof(buf),0);if(n<=0)return;body.append(buf,n);}
    map<string,string> f;
    if(method=="POST"&&path=="/add-vehicle"){bool ok=addVehicle(body,ct);sendMessage(client,ok?"Vehicle Added":"Add Failed",ok?"Vehicle added successfully.":"Invalid details, password or image.","/vehicle.html");return;}
    if(method=="POST"&&path=="/edit-vehicle"){bool ok=editVehicle(body,ct);sendMessage(client,ok?"Vehicle Updated":"Edit Failed",ok?"Vehicle details updated.":"Could not update vehicle.","/vehicle.html");return;}
    if(method=="POST"&&path=="/delete-vehicle"){f=parseUrlEncoded(body);bool ok=f["admin_password"]==DELETE_PASSWORD&&deleteVehicle(f["vehicle_no"]);sendMessage(client,ok?"Vehicle Deleted":"Delete Failed",ok?"Vehicle deleted.":"Wrong password, active rental or vehicle not found.","/vehicle.html");return;}
    if(method=="POST"&&path=="/update-status"){f=parseUrlEncoded(body);bool ok=updateVehicleStatus(f["vehicle_no"],atoi(f["status"].c_str()));sendMessage(client,ok?"Status Updated":"Update Failed",ok?"Status updated.":"Could not update status. Active rentals must be returned first.","/vehicle.html");return;}
    if(method=="POST"&&path=="/add-customer"){f=parseUrlEncoded(body);bool ok=addCustomer(f["name"],f["contact"]);sendMessage(client,ok?"Customer Added":"Add Failed",ok?"Customer added. Customer ID: "+to_string(nextCustomerID()-1):"Check name and contact number. Name max 19 characters; contact max 14 digits.","/customer.html");return;}
    if(method=="POST"&&path=="/edit-customer"){f=parseUrlEncoded(body);bool ok=editCustomer(atoi(f["customer_id"].c_str()),f["name"],f["contact"]);sendMessage(client,ok?"Customer Updated":"Edit Failed",ok?"Customer details updated.":"Could not update customer details.","/customer.html");return;}
    if(method=="POST"&&path=="/delete-customer"){f=parseUrlEncoded(body);bool ok=f["admin_password"]==DELETE_PASSWORD&&deleteCustomer(atoi(f["customer_id"].c_str()));sendMessage(client,ok?"Customer Deleted":"Delete Failed",ok?"Customer deleted.":"Wrong password, active rental or customer not found.","/customer.html");return;}
    if(method=="POST"&&path=="/rent-vehicle"){f=parseUrlEncoded(body);bool ok=rentVehicle(atoi(f["customer_id"].c_str()),f["vehicle_no"]);sendMessage(client,ok?"Vehicle Rented":"Rental Failed",ok?"Vehicle rented successfully.":"Check customer and vehicle. Vehicle may already be rented.","/rental.html");return;}
    if(method=="POST"&&path=="/return-vehicle"){f=parseUrlEncoded(body);bool ok=returnRental(atoi(f["rental_id"].c_str()));sendMessage(client,ok?"Vehicle Returned":"Return Failed",ok?"Vehicle returned successfully.":"Active rental not found.","/return.html");return;}
    if(method=="GET"&&(path=="/"||path=="/index.html")){string p=dashboardPage();if(p.empty()){sendResponse(client,"404 Not Found","text/plain","index.html not found.");return;}sendResponse(client,"200 OK","text/html; charset=utf-8",p);return;}
    if(method=="GET"&&path=="/vehicle.html"){string p=loadPage("../1frontend/vehicle.html");if(p.empty()){sendResponse(client,"404 Not Found","text/plain","vehicle.html not found.");return;}map<string,string> z=parseUrlEncoded(query);string s=z["search"];replaceText(p,"<!-- VEHICLE_ROWS -->",getVehicleRows(s));replaceText(p,"<!-- VEHICLE_SEARCH_VALUE -->",htmlEscape(s));sendResponse(client,"200 OK","text/html; charset=utf-8",p);return;}
    if(method=="GET"&&path=="/customer.html"){string p=loadPage("../1frontend/customer.html");if(p.empty()){sendResponse(client,"404 Not Found","text/plain","customer.html not found.");return;}map<string,string> z=parseUrlEncoded(query);string s=z["search"];replaceText(p,"<!-- CUSTOMER_ROWS -->",getCustomerRows(s));replaceText(p,"<!-- CUSTOMER_SEARCH_VALUE -->",htmlEscape(s));replaceText(p,"<!-- NEXT_CUSTOMER_ID -->",to_string(nextCustomerID()));sendResponse(client,"200 OK","text/html; charset=utf-8",p);return;}
    if(method=="GET"&&path=="/rental.html"){string p=loadPage("../1frontend/rental.html");if(p.empty()){sendResponse(client,"404 Not Found","text/plain","rental.html not found.");return;}replaceText(p,"<!-- CUSTOMER_OPTIONS -->",getCustomerOptions());replaceText(p,"<!-- AVAILABLE_VEHICLE_OPTIONS -->",getAvailableVehicleOptions());replaceText(p,"<!-- RENTAL_ROWS -->",getRentalRows(false));sendResponse(client,"200 OK","text/html; charset=utf-8",p);return;}
    if(method=="GET"&&path=="/return.html"){string p=loadPage("../1frontend/return.html");if(p.empty()){sendResponse(client,"404 Not Found","text/plain","return.html not found.");return;}replaceText(p,"<!-- RENTED_VEHICLE_OPTIONS -->",getRentedVehicleOptions());replaceText(p,"<!-- ACTIVE_RENTAL_ROWS -->",getRentalRows(true));sendResponse(client,"200 OK","text/html; charset=utf-8",p);return;}
    if(method=="GET"&&path.find("/images/")==0){string name=path.substr(8);for(size_t i=0;i<name.size();i++)if(!isalnum((unsigned char)name[i])&&name[i]!='.'&&name[i]!='_'&&name[i]!='-')return;string data=readFile(string(IMAGE_FOLDER)+name);if(data.empty()){sendResponse(client,"404 Not Found","text/plain","Image not found.");return;}string ext=lowerCase(name);string type=ext.find(".png")!=string::npos?"image/png":(ext.find(".webp")!=string::npos?"image/webp":"image/jpeg");sendResponse(client,"200 OK",type,data);return;}
    if(method=="GET"&&path=="/style.css"){string css=readFile("../1frontend/style.css");if(css.empty()){sendResponse(client,"404 Not Found","text/plain","CSS file not found.");return;}sendResponse(client,"200 OK","text/css",css);return;}
    sendResponse(client,"404 Not Found","text/plain","Page not found.");
}

int main() {
    WSADATA wsa;if(WSAStartup(MAKEWORD(2,2),&wsa)!=0){cout<<"Winsock initialization failed.\n";return 1;}
    SOCKET server=socket(AF_INET,SOCK_STREAM,0);if(server==INVALID_SOCKET){cout<<"Socket creation failed.\n";WSACleanup();return 1;}
    sockaddr_in address;address.sin_family=AF_INET;address.sin_port=htons(8080);address.sin_addr.s_addr=inet_addr("127.0.0.1");
    if(bind(server,(sockaddr*)&address,sizeof(address))==SOCKET_ERROR){cout<<"Port 8080 is busy or could not be opened.\n";closesocket(server);WSACleanup();return 1;}
    if(listen(server,5)==SOCKET_ERROR){cout<<"Server could not start listening.\n";closesocket(server);WSACleanup();return 1;}
    cout<<"Vehicle Rental Server Started!\nOpen: http://127.0.0.1:8080\nPress Ctrl + C to stop.\n";
    while(true){SOCKET client=accept(server,NULL,NULL);if(client!=INVALID_SOCKET){handleRequest(client);closesocket(client);}}
    closesocket(server);WSACleanup();return 0;
}
