/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
// Bounded integer-only JSON for diagnostic commands, not a general JSON library.
// Uses the project's existing UTF-8 JSON writer. No new runtime dependency.
#include "json.hpp"
#include <map>
#include <vector>
#include <variant>
#include <limits>
#include <type_traits>
#include <cctype>
namespace simapp { namespace diagnostic {
class CommandJson {
public:
    using List=std::vector<CommandJson>;using Fields=std::map<std::string,CommandJson>;
    CommandJson():data_(nullptr){}
    CommandJson(bool v):data_(v){}
    template<class T,typename std::enable_if<std::is_integral<T>::value&&!std::is_same<T,bool>::value,int>::type=0>
    CommandJson(T v){if constexpr(std::is_signed<T>::value)data_=int64_t(v);else data_=uint64_t(v);}
    CommandJson(const char* v):data_(std::string(v)){}
    CommandJson(std::string v):data_(std::move(v)){}
    CommandJson(std::initializer_list<std::pair<const std::string,CommandJson>> fields):data_(Fields(fields)){}
    static CommandJson array(){CommandJson j;j.data_=List{};return j;}
    static CommandJson object(){CommandJson j;j.data_=Fields{};return j;}
    bool is_object()const{return std::holds_alternative<Fields>(data_);}
    bool is_array()const{return std::holds_alternative<List>(data_);}
    bool is_string()const{return std::holds_alternative<std::string>(data_);}
    bool is_boolean()const{return std::holds_alternative<bool>(data_);}
    bool is_number_unsigned()const{return std::holds_alternative<uint64_t>(data_);}
    bool is_number_integer()const{return is_number_unsigned()||std::holds_alternative<int64_t>(data_);}
    const Fields& Object()const{return std::get<Fields>(data_);}
    List& Array(){return std::get<List>(data_);}const List& Array()const{return std::get<List>(data_);}
    bool contains(const std::string& k)const{return is_object()&&Object().count(k);}
    CommandJson& operator[](const std::string& k){return std::get<Fields>(data_)[k];}
    const CommandJson& operator[](const std::string& k)const{return Object().at(k);}
    CommandJson& operator[](size_t n){return Array().at(n);}const CommandJson& operator[](size_t n)const{return Array().at(n);}
    size_t size()const{return is_object()?Object().size():is_array()?Array().size():0;}
    bool empty()const{return size()==0;}
    void push_back(CommandJson j){Array().push_back(std::move(j));}
    template<class T>T get()const{
        if constexpr(std::is_same<T,std::string>::value)return std::get<std::string>(data_);
        else if constexpr(std::is_same<T,bool>::value)return std::get<bool>(data_);
        else {
            static_assert(std::is_integral<T>::value,"integer fields only");
            if(is_number_unsigned()){auto n=std::get<uint64_t>(data_);if(n>uint64_t(std::numeric_limits<T>::max()))throw std::runtime_error("integer_range");return T(n);}
            if(!std::holds_alternative<int64_t>(data_))throw std::runtime_error("invalid_integer");
            auto n=std::get<int64_t>(data_);
            if constexpr(std::is_unsigned<T>::value){if(n<0||uint64_t(n)>std::numeric_limits<T>::max())throw std::runtime_error("integer_range");}
            else if(n<std::numeric_limits<T>::min()||n>std::numeric_limits<T>::max())throw std::runtime_error("integer_range");
            return T(n);
        }
    }
    template<class T>T value(const std::string& k,T fallback)const{return contains(k)?(*this)[k].get<T>():fallback;}
    bool operator==(const CommandJson& b)const{
        if(is_number_integer()&&b.is_number_integer()){
            if(is_number_unsigned()&&b.is_number_unsigned())return get<uint64_t>()==b.get<uint64_t>();
            if(!is_number_unsigned()&&!b.is_number_unsigned())return get<int64_t>()==b.get<int64_t>();
            const auto& u=is_number_unsigned()?*this:b;const auto& s=is_number_unsigned()?b:*this;
            return s.get<int64_t>()>=0&&u.get<uint64_t>()==uint64_t(s.get<int64_t>());
        }return data_==b.data_;
    }
    bool operator!=(const CommandJson& b)const{return !(*this==b);}
    std::string dump(int = -1)const{
        if(is_string())return json_utf8(get<std::string>());
        if(is_boolean())return get<bool>()?"true":"false";
        if(is_number_unsigned())return std::to_string(get<uint64_t>());
        if(is_number_integer())return std::to_string(get<int64_t>());
        std::string out=is_object()?"{":"[";bool comma=false;
        if(is_object()){for(const auto& pair:Object()){if(comma)out+=",";comma=true;out+=json_utf8(pair.first)+":"+pair.second.dump();}}
        else if(is_array()){for(const auto& item:Array()){if(comma)out+=",";comma=true;out+=item.dump();}}
        else return "null";
        return out+(is_object()?"}":"]");
    }
    static CommandJson Parse(const std::string& text){
        struct Reader {
            const std::string& s;size_t at=0,nodes=0;
            void ws(){while(at<s.size()&&(s[at]==' '||s[at]=='\n'||s[at]=='\r'||s[at]=='\t'))++at;}
            bool take(char c){ws();if(at<s.size()&&s[at]==c){++at;return true;}return false;}
            [[noreturn]] void bad(){throw std::runtime_error("invalid_command_json");}
            unsigned hex(){unsigned n=0;for(int i=0;i<4;++i){if(at>=s.size())bad();char c=s[at++];n*=16;if(c>='0'&&c<='9')n+=c-'0';else if(c>='a'&&c<='f')n+=c-'a'+10;else if(c>='A'&&c<='F')n+=c-'A'+10;else bad();}return n;}
            void utf8(std::string& out,unsigned cp){
                if(cp<0x80)out+=char(cp);else if(cp<0x800){out+=char(0xc0|(cp>>6));out+=char(0x80|(cp&63));}
                else if(cp<0x10000){out+=char(0xe0|(cp>>12));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}
                else {out+=char(0xf0|(cp>>18));out+=char(0x80|((cp>>12)&63));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}
            }
            std::string str(){
                if(!take('"'))bad();std::string out;
                while(at<s.size()){
                    unsigned char c=s[at++];if(c=='"'){if(!odh_json_detail::valid_utf8(out))bad();return out;}if(c<32)bad();
                    if(c!='\\'){out+=char(c);continue;}if(at>=s.size())bad();c=s[at++];
                    switch(c){case '"':case '\\':case '/':out+=char(c);break;case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;
                    case 'u':{auto cp=hex();if(cp>=0xd800&&cp<=0xdbff){if(at+2>s.size()||s[at++]!='\\'||s[at++]!='u')bad();auto low=hex();if(low<0xdc00||low>0xdfff)bad();cp=0x10000+((cp-0xd800)<<10)+low-0xdc00;}else if(cp>=0xdc00&&cp<=0xdfff)bad();utf8(out,cp);break;}
                    default:bad();}
                }bad();
            }
            CommandJson read(unsigned depth){
                if(depth>16||++nodes>8192)bad();ws();if(at>=s.size())bad();char c=s[at];
                if(c=='"')return CommandJson(str());
                if(take('{')){auto out=CommandJson::object();if(take('}'))return out;
                    do{auto key=str();if(out.contains(key)||out.size()>=64||!take(':'))bad();out[key]=read(depth+1);}while(take(','));if(!take('}'))bad();return out;}
                if(take('[')){auto out=CommandJson::array();if(take(']'))return out;
                    do{out.push_back(read(depth+1));}while(take(','));if(!take(']'))bad();return out;}
                ws();for(const auto& literal:std::vector<std::pair<std::string,CommandJson>>{{"true",true},{"false",false},{"null",CommandJson{}}})
                    if(s.compare(at,literal.first.size(),literal.first)==0){at+=literal.first.size();return literal.second;}
                bool negative=false;if(at<s.size()&&s[at]=='-'){negative=true;++at;}
                if(at>=s.size()||s[at]<'0'||s[at]>'9')bad();const auto start=at;uint64_t n=0;
                do{unsigned d=s[at++]-'0';if(n>(std::numeric_limits<uint64_t>::max()-d)/10)bad();n=n*10+d;}while(at<s.size()&&s[at]>='0'&&s[at]<='9');
                if(at-start>1&&s[start]=='0')bad();if(at<s.size()&&(s[at]=='.'||s[at]=='e'||s[at]=='E'))bad();
                if(!negative)return CommandJson(n);if(n>uint64_t(std::numeric_limits<int64_t>::max())+1)bad();
                return n==uint64_t(std::numeric_limits<int64_t>::max())+1?CommandJson(std::numeric_limits<int64_t>::min()):CommandJson(-int64_t(n));
            }
        } reader{text};if(text.size()>65536)throw std::runtime_error("command_json_size");auto out=reader.read(0);reader.ws();if(reader.at!=text.size())reader.bad();return out;
    }
private:
    std::variant<std::nullptr_t,bool,int64_t,uint64_t,std::string,List,Fields> data_;
};
}}