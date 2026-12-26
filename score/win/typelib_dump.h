// 형 설명서를 통째로 찍는다. t_typelib가 우리 설명서에, 손으로 돌리는 dump가 큰 설명서에 쓴다.
static void td(ITypeInfo *t, TYPEDESC *d, int deep) {
  if (deep > 9) return;
  if (d->vt == VT_PTR || d->vt == VT_SAFEARRAY) { printf(d->vt == VT_PTR ? "*" : "SA "); td(t, d->lptdesc, deep + 1); }
  else if (d->vt == VT_CARRAY) { for (int i = 0; i < d->lpadesc->cDims; i++) printf("[%d..%d]", (int)d->lpadesc->rgbounds[i].lLbound, (int)d->lpadesc->rgbounds[i].cElements); td(t, &d->lpadesc->tdescElem, deep + 1); }
  else if (d->vt == VT_USERDEFINED) { ITypeInfo *r = 0; BSTR n = 0; HRESULT h = ITypeInfo_GetRefTypeInfo(t, d->hreftype, &r); if (h) { printf("<%x>", (int)h); return; } ITypeInfo_GetDocumentation(r, -1, &n, 0, 0, 0); printf("<%ls>", n ? n : L"-"); SysFreeString(n); ITypeInfo_Release(r); }
  else printf("%d", d->vt);
}
static void val(VARIANT *v) {
  if (v->vt == VT_BSTR) printf("bstr:%ls", V_BSTR(v) ? V_BSTR(v) : L"-"); else if (v->vt == VT_R8) printf("r8:%g", V_R8(v)); else if (v->vt == VT_R4) printf("r4:%g", V_R4(v));
  else if (v->vt == VT_CY) printf("cy:%d", (int)V_CY(v).int64); else if (v->vt == VT_BOOL || v->vt == VT_I2) printf("%d:%d", v->vt, V_I2(v)); else if (v->vt == VT_EMPTY) printf("빔"); else printf("%d:%d", v->vt, (int)V_I4(v));
}
static void ed(ITypeInfo *t, ELEMDESC *e) { td(t, &e->tdesc, 0); printf("/%x", e->paramdesc.wParamFlags); if (e->paramdesc.wParamFlags & 32) { printf("="); val(&e->paramdesc.pparamdescex->varDefaultValue); } }
static void doc(ITypeInfo *t, int id) { BSTR n = 0, h = 0; DWORD c = 0; HRESULT r = ITypeInfo_GetDocumentation(t, id, &n, &h, &c, 0); printf(" %x \"%ls\" \"%ls\" %x", (int)r, n ? n : L"-", h ? h : L"-", (int)c); SysFreeString(n); SysFreeString(h); }
static void guid(REFGUID g) { OLECHAR s[50]; StringFromGUID2(g, s, 50); printf("%ls", s); }
static void info(ITypeInfo *t) {
  TYPEATTR *a; HRESULT r = ITypeInfo_GetTypeAttr(t, &a); if (r) { printf("속성 %x\n", (int)r); return; }
  printf("## "); doc(t, -1); printf(" "); guid(&a->guid); printf(" 종류%d 함수%d 변수%d 물림%d 표%d 정렬%d 크기%d 꼬리%x %d.%d %x %x\n", a->typekind, a->cFuncs, a->cVars, a->cImplTypes, a->cbSizeVft, a->cbAlignment, (int)a->cbSizeInstance, a->wTypeFlags, a->wMajorVerNum, a->wMinorVerNum, (int)a->memidConstructor, (int)a->memidDestructor);
  if (a->typekind == TKIND_ALIAS) { printf("  별명 "); td(t, &a->tdescAlias, 0); puts(""); }
  for (int i = 0; i < a->cImplTypes; i++) {
    HREFTYPE h; int f = 0; ITypeInfo *b; BSTR n = 0; r = ITypeInfo_GetRefTypeOfImplType(t, i, &h); HRESULT q = ITypeInfo_GetImplTypeFlags(t, i, &f);
    if (!r && !(r = ITypeInfo_GetRefTypeInfo(t, h, &b))) { ITypeInfo_GetDocumentation(b, -1, &n, 0, 0, 0); ITypeInfo_Release(b); }
    printf("  물림 %x %x %x %ls\n", (int)r, (int)q, f, n ? n : L"-"); SysFreeString(n);
  }
  for (int i = 0; i < a->cFuncs; i++) {
    FUNCDESC *f; BSTR n[40]; UINT k = 0; if ((r = ITypeInfo_GetFuncDesc(t, i, &f))) { printf("  함수 %x\n", (int)r); continue; }
    printf("  함수 %x 종류%d 부름%d 약속%d 칸%d 인자%d 선택%d 꼬리%x ", (int)f->memid, f->funckind, f->invkind, f->callconv, f->oVft, f->cParams, f->cParamsOpt, f->wFuncFlags); ed(t, &f->elemdescFunc); printf(" (");
    for (int j = 0; j < f->cParams; j++) { printf(" "); ed(t, f->lprgelemdescParam + j); } printf(" )"); doc(t, f->memid);
    r = ITypeInfo_GetNames(t, f->memid, n, 40, &k); printf(" 이름 %x", (int)r); for (int j = 0; j < k; j++) { printf(" %ls", n[j]); SysFreeString(n[j]); } puts("");
    ITypeInfo_ReleaseFuncDesc(t, f);
  }
  for (int i = 0; i < a->cVars; i++) {
    VARDESC *v; if ((r = ITypeInfo_GetVarDesc(t, i, &v))) { printf("  변수 %x\n", (int)r); continue; }
    printf("  변수 %x 종류%d 꼬리%x ", (int)v->memid, v->varkind, v->wVarFlags); ed(t, &v->elemdescVar); if (v->varkind == VAR_CONST) { printf(" 값 "); val(v->lpvarValue); } else printf(" 자리%d", (int)v->oInst); doc(t, v->memid); puts("");
    ITypeInfo_ReleaseVarDesc(t, v);
  }
  if (a->typekind == TKIND_DISPATCH && a->wTypeFlags & TYPEFLAG_FDUAL) { HREFTYPE h; ITypeInfo *b; r = ITypeInfo_GetRefTypeOfImplType(t, -1, &h); if (!r && !(r = ITypeInfo_GetRefTypeInfo(t, h, &b))) { printf("  다른 쪽:"); info(b); ITypeInfo_Release(b); } else printf("  다른 쪽 %x\n", (int)r); }
  ITypeInfo_ReleaseTypeAttr(t, a);
}
static void dump(ITypeLib *l) {
  TLIBATTR *a; BSTR n = 0, h = 0, f = 0; DWORD c = 0; ITypeLib_GetLibAttr(l, &a); guid(&a->guid); printf(" 말%x 계통%d %d.%d 꼬리%x\n", (int)a->lcid, a->syskind, a->wMajorVerNum, a->wMinorVerNum, a->wLibFlags); ITypeLib_ReleaseTLibAttr(l, a);
  ITypeLib_GetDocumentation(l, -1, &n, &h, &c, &f); printf("\"%ls\" \"%ls\" %x \"%ls\"\n", n ? n : L"-", h ? h : L"-", (int)c, f ? f : L"-");
  for (UINT i = 0, k = ITypeLib_GetTypeInfoCount(l); i < k; i++) { ITypeInfo *t; TYPEKIND q; ITypeLib_GetTypeInfoType(l, i, &q); printf("[%d %d] ", i, q); if (ITypeLib_GetTypeInfo(l, i, &t)) { puts("?"); continue; } info(t); ITypeInfo_Release(t); }
}
