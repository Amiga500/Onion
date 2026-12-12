#ifndef REDAMP_PATH_IDENTITY_H
#define REDAMP_PATH_IDENTITY_H
#include <string.h>
#include <stddef.h>
/* Canonicalize absolute local paths only. Never rewrite a URL. */
static inline int path_normalize(const char *in,char *out,size_t cap){
    size_t n=strlen(in);if(n>=cap)return 0;
    if(in[0]!='/'){memmove(out,in,n+1);return 1;}
    size_t used=1;out[0]='/';const char *p=in+1;
    while(*p){while(*p=='/')p++;const char *q=p;while(*q&&*q!='/')q++;
        size_t k=(size_t)(q-p);if(!k)break;
        if(k==1&&p[0]=='.'){}
        else if(k==2&&p[0]=='.'&&p[1]=='.'){
            while(used>1&&out[used-1]!='/')used--;
            if(used>1)used--;
        }else{if(used>1)out[used++]='/';memmove(out+used,p,k);used+=k;}
        p=q;
    }
    out[used]=0;return 1;
}
static inline int path_needs_normalizing(const char *p){
    size_t n=strlen(p);
    return strstr(p,"//")||strstr(p,"/./")||strstr(p,"/../")||
        (n>=2&&!strcmp(p+n-2,"/."))||(n>=3&&!strcmp(p+n-3,"/.."))||(n>1&&p[n-1]=='/');
}
static inline int path_equal(const char *a,const char *b){
    if(!a||!b)return 0;
    if(!strcmp(a,b))return 1;
    if(a[0]!='/'||b[0]!='/'||(!path_needs_normalizing(a)&&!path_needs_normalizing(b)))return 0;
    char x[2048],y[2048];return path_normalize(a,x,sizeof x)&&path_normalize(b,y,sizeof y)&&!strcmp(x,y);
}
static inline void strip_playlist_bom(char *line,int *first){
    if(*first){*first=0;if(!strncmp(line,"\xef\xbb\xbf",3))memmove(line,line+3,strlen(line+3)+1);}
}
#endif
