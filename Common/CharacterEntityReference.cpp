// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "CharacterEntityReference.h"
#include "Map.h"

namespace CharacterEntityReference {

namespace {

struct Entity
{
	const UChar* name;
	UChar ch;
};

// List from:
// http://www.w3.org/TR/html4/sgml/entities.html
// http://www.w3.org/TR/xhtml1/#C_16
static Entity kEntities[] =
{
	// for markup-significant and internationalization characters
	{ USTR("quot"), (UChar)34 },
	{ USTR("amp"), (UChar)38 },
	{ USTR("apos"), (UChar)39 },
	{ USTR("lt"), (UChar)60 },
	{ USTR("gt"), (UChar)62 },
	{ USTR("OElig"), (UChar)338 },
	{ USTR("oelig"), (UChar)339 },
	{ USTR("Scaron"), (UChar)352 },
	{ USTR("scaron"), (UChar)353 },
	{ USTR("Yuml"), (UChar)376 },
	{ USTR("circ"), (UChar)710 },
	{ USTR("tilde"), (UChar)732 },
	{ USTR("ensp"), (UChar)8194 },
	{ USTR("emsp"), (UChar)8195 },
	{ USTR("thinsp"), (UChar)8201 },
	{ USTR("zwnj"), (UChar)8204 },
	{ USTR("zwj"), (UChar)8205 },
	{ USTR("lrm"), (UChar)8206 },
	{ USTR("rlm"), (UChar)8207 },
	{ USTR("ndash"), (UChar)8211 },
	{ USTR("mdash"), (UChar)8212 },
	{ USTR("lsquo"), (UChar)8216 },
	{ USTR("rsquo"), (UChar)8217 },
	{ USTR("sbquo"), (UChar)8218 },
	{ USTR("ldquo"), (UChar)8220 },
	{ USTR("rdquo"), (UChar)8221 },
	{ USTR("bdquo"), (UChar)8222 },
	{ USTR("dagger"), (UChar)8224 },
	{ USTR("Dagger"), (UChar)8225 },
	{ USTR("permil"), (UChar)8240 },
	{ USTR("lsaquo"), (UChar)8249 },
	{ USTR("rsaquo"), (UChar)8250 },
	{ USTR("euro"), (UChar)8364 },

	// for ISO 8859-1 characters
	{ USTR("nbsp"), (UChar)160 },
	{ USTR("iexcl"), (UChar)161 },
	{ USTR("cent"), (UChar)162 },
	{ USTR("pound"), (UChar)163 },
	{ USTR("curren"), (UChar)164 },
	{ USTR("yen"), (UChar)165 },
	{ USTR("brvbar"), (UChar)166 },
	{ USTR("sect"), (UChar)167 },
	{ USTR("uml"), (UChar)168 },
	{ USTR("copy"), (UChar)169 },
	{ USTR("ordf"), (UChar)170 },
	{ USTR("laquo"), (UChar)171 },
	{ USTR("not"), (UChar)172 },
	{ USTR("shy"), (UChar)173 },
	{ USTR("reg"), (UChar)174 },
	{ USTR("macr"), (UChar)175 },
	{ USTR("deg"), (UChar)176 },
	{ USTR("plusmn"), (UChar)177 },
	{ USTR("sup2"), (UChar)178 },
	{ USTR("sup3"), (UChar)179 },
	{ USTR("acute"), (UChar)180 },
	{ USTR("micro"), (UChar)181 },
	{ USTR("para"), (UChar)182 },
	{ USTR("middot"), (UChar)183 },
	{ USTR("cedil"), (UChar)184 },
	{ USTR("sup1"), (UChar)185 },
	{ USTR("ordm"), (UChar)186 },
	{ USTR("raquo"), (UChar)187 },
	{ USTR("frac14"), (UChar)188 },
	{ USTR("frac12"), (UChar)189 },
	{ USTR("frac34"), (UChar)190 },
	{ USTR("iquest"), (UChar)191 },
	{ USTR("Agrave"), (UChar)192 },
	{ USTR("Aacute"), (UChar)193 },
	{ USTR("Acirc"), (UChar)194 },
	{ USTR("Atilde"), (UChar)195 },
	{ USTR("Auml"), (UChar)196 },
	{ USTR("Aring"), (UChar)197 },
	{ USTR("AElig"), (UChar)198 },
	{ USTR("Ccedil"), (UChar)199 },
	{ USTR("Egrave"), (UChar)200 },
	{ USTR("Eacute"), (UChar)201 },
	{ USTR("Ecirc"), (UChar)202 },
	{ USTR("Euml"), (UChar)203 },
	{ USTR("Igrave"), (UChar)204 },
	{ USTR("Iacute"), (UChar)205 },
	{ USTR("Icirc"), (UChar)206 },
	{ USTR("Iuml"), (UChar)207 },
	{ USTR("ETH"), (UChar)208 },
	{ USTR("Ntilde"), (UChar)209 },
	{ USTR("Ograve"), (UChar)210 },
	{ USTR("Oacute"), (UChar)211 },
	{ USTR("Ocirc"), (UChar)212 },
	{ USTR("Otilde"), (UChar)213 },
	{ USTR("Ouml"), (UChar)214 },
	{ USTR("times"), (UChar)215 },
	{ USTR("Oslash"), (UChar)216 },
	{ USTR("Ugrave"), (UChar)217 },
	{ USTR("Uacute"), (UChar)218 },
	{ USTR("Ucirc"), (UChar)219 },
	{ USTR("Uuml"), (UChar)220 },
	{ USTR("Yacute"), (UChar)221 },
	{ USTR("THORN"), (UChar)222 },
	{ USTR("szlig"), (UChar)223 },
	{ USTR("agrave"), (UChar)224 },
	{ USTR("aacute"), (UChar)225 },
	{ USTR("acirc"), (UChar)226 },
	{ USTR("atilde"), (UChar)227 },
	{ USTR("auml"), (UChar)228 },
	{ USTR("aring"), (UChar)229 },
	{ USTR("aelig"), (UChar)230 },
	{ USTR("ccedil"), (UChar)231 },
	{ USTR("egrave"), (UChar)232 },
	{ USTR("eacute"), (UChar)233 },
	{ USTR("ecirc"), (UChar)234 },
	{ USTR("euml"), (UChar)235 },
	{ USTR("igrave"), (UChar)236 },
	{ USTR("iacute"), (UChar)237 },
	{ USTR("icirc"), (UChar)238 },
	{ USTR("iuml"), (UChar)239 },
	{ USTR("eth"), (UChar)240 },
	{ USTR("ntilde"), (UChar)241 },
	{ USTR("ograve"), (UChar)242 },
	{ USTR("oacute"), (UChar)243 },
	{ USTR("ocirc"), (UChar)244 },
	{ USTR("otilde"), (UChar)245 },
	{ USTR("ouml"), (UChar)246 },
	{ USTR("divide"), (UChar)247 },
	{ USTR("oslash"), (UChar)248 },
	{ USTR("ugrave"), (UChar)249 },
	{ USTR("uacute"), (UChar)250 },
	{ USTR("ucirc"), (UChar)251 },
	{ USTR("uuml"), (UChar)252 },
	{ USTR("yacute"), (UChar)253 },
	{ USTR("thorn"), (UChar)254 },
	{ USTR("yuml"), (UChar)255 },

	// for symbols, mathematical symbols, and Greek letters
	{ USTR("fnof"), (UChar)402 },
	{ USTR("Alpha"), (UChar)913 },
	{ USTR("Beta"), (UChar)914 },
	{ USTR("Gamma"), (UChar)915 },
	{ USTR("Delta"), (UChar)916 },
	{ USTR("Epsilon"), (UChar)917 },
	{ USTR("Zeta"), (UChar)918 },
	{ USTR("Eta"), (UChar)919 },
	{ USTR("Theta"), (UChar)920 },
	{ USTR("Iota"), (UChar)921 },
	{ USTR("Kappa"), (UChar)922 },
	{ USTR("Lambda"), (UChar)923 },
	{ USTR("Mu"), (UChar)924 },
	{ USTR("Nu"), (UChar)925 },
	{ USTR("Xi"), (UChar)926 },
	{ USTR("Omicron"), (UChar)927 },
	{ USTR("Pi"), (UChar)928 },
	{ USTR("Rho"), (UChar)929 },
	{ USTR("Sigma"), (UChar)931 },
	{ USTR("Tau"), (UChar)932 },
	{ USTR("Upsilon"), (UChar)933 },
	{ USTR("Phi"), (UChar)934 },
	{ USTR("Chi"), (UChar)935 },
	{ USTR("Psi"), (UChar)936 },
	{ USTR("Omega"), (UChar)937 },
	{ USTR("alpha"), (UChar)945 },
	{ USTR("beta"), (UChar)946 },
	{ USTR("gamma"), (UChar)947 },
	{ USTR("delta"), (UChar)948 },
	{ USTR("epsilon"), (UChar)949 },
	{ USTR("zeta"), (UChar)950 },
	{ USTR("eta"), (UChar)951 },
	{ USTR("theta"), (UChar)952 },
	{ USTR("iota"), (UChar)953 },
	{ USTR("kappa"), (UChar)954 },
	{ USTR("lambda"), (UChar)955 },
	{ USTR("mu"), (UChar)956 },
	{ USTR("nu"), (UChar)957 },
	{ USTR("xi"), (UChar)958 },
	{ USTR("omicron"), (UChar)959 },
	{ USTR("pi"), (UChar)960 },
	{ USTR("rho"), (UChar)961 },
	{ USTR("sigmaf"), (UChar)962 },
	{ USTR("sigma"), (UChar)963 },
	{ USTR("tau"), (UChar)964 },
	{ USTR("upsilon"), (UChar)965 },
	{ USTR("phi"), (UChar)966 },
	{ USTR("chi"), (UChar)967 },
	{ USTR("psi"), (UChar)968 },
	{ USTR("omega"), (UChar)969 },
	{ USTR("thetasym"), (UChar)977 },
	{ USTR("upsih"), (UChar)978 },
	{ USTR("piv"), (UChar)982 },
	{ USTR("bull"), (UChar)8226 },
	{ USTR("hellip"), (UChar)8230 },
	{ USTR("prime"), (UChar)8242 },
	{ USTR("Prime"), (UChar)8243 },
	{ USTR("oline"), (UChar)8254 },
	{ USTR("frasl"), (UChar)8260 },
	{ USTR("weierp"), (UChar)8472 },
	{ USTR("image"), (UChar)8465 },
	{ USTR("real"), (UChar)8476 },
	{ USTR("trade"), (UChar)8482 },
	{ USTR("alefsym"), (UChar)8501 },
	{ USTR("larr"), (UChar)8592 },
	{ USTR("uarr"), (UChar)8593 },
	{ USTR("rarr"), (UChar)8594 },
	{ USTR("darr"), (UChar)8595 },
	{ USTR("harr"), (UChar)8596 },
	{ USTR("crarr"), (UChar)8629 },
	{ USTR("lArr"), (UChar)8656 },
	{ USTR("uArr"), (UChar)8657 },
	{ USTR("rArr"), (UChar)8658 },
	{ USTR("dArr"), (UChar)8659 },
	{ USTR("hArr"), (UChar)8660 },
	{ USTR("forall"), (UChar)8704 },
	{ USTR("part"), (UChar)8706 },
	{ USTR("exist"), (UChar)8707 },
	{ USTR("empty"), (UChar)8709 },
	{ USTR("nabla"), (UChar)8711 },
	{ USTR("isin"), (UChar)8712 },
	{ USTR("notin"), (UChar)8713 },
	{ USTR("ni"), (UChar)8715 },
	{ USTR("prod"), (UChar)8719 },
	{ USTR("sum"), (UChar)8721 },
	{ USTR("minus"), (UChar)8722 },
	{ USTR("lowast"), (UChar)8727 },
	{ USTR("radic"), (UChar)8730 },
	{ USTR("prop"), (UChar)8733 },
	{ USTR("infin"), (UChar)8734 },
	{ USTR("ang"), (UChar)8736 },
	{ USTR("and"), (UChar)8743 },
	{ USTR("or"), (UChar)8744 },
	{ USTR("cap"), (UChar)8745 },
	{ USTR("cup"), (UChar)8746 },
	{ USTR("int"), (UChar)8747 },
	{ USTR("there4"), (UChar)8756 },
	{ USTR("sim"), (UChar)8764 },
	{ USTR("cong"), (UChar)8773 },
	{ USTR("asymp"), (UChar)8776 },
	{ USTR("ne"), (UChar)8800 },
	{ USTR("equiv"), (UChar)8801 },
	{ USTR("le"), (UChar)8804 },
	{ USTR("ge"), (UChar)8805 },
	{ USTR("sub"), (UChar)8834 },
	{ USTR("sup"), (UChar)8835 },
	{ USTR("nsub"), (UChar)8836 },
	{ USTR("sube"), (UChar)8838 },
	{ USTR("supe"), (UChar)8839 },
	{ USTR("oplus"), (UChar)8853 },
	{ USTR("otimes"), (UChar)8855 },
	{ USTR("perp"), (UChar)8869 },
	{ USTR("sdot"), (UChar)8901 },
	{ USTR("lceil"), (UChar)8968 },
	{ USTR("rceil"), (UChar)8969 },
	{ USTR("lfloor"), (UChar)8970 },
	{ USTR("rfloor"), (UChar)8971 },
	{ USTR("lang"), (UChar)9001 },
	{ USTR("rang"), (UChar)9002 },
	{ USTR("loz"), (UChar)9674 },
	{ USTR("spades"), (UChar)9824 },
	{ USTR("clubs"), (UChar)9827 },
	{ USTR("hearts"), (UChar)9829 },
	{ USTR("diams"), (UChar)9830 }
};

UChar GetEntityChar(const UString& entity)
{
	static StringMap<UChar> s_Map = []()
	{
		StringMap<UChar> map;
		const size_t entityCount = _countof(kEntities);
		map.rehash(entityCount);
		for (size_t i = 0; i < entityCount; ++i)
		{
			map.emplace(kEntities[i].name, kEntities[i].ch);
		}
		return map;
	} ();

	auto it = s_Map.find(entity);
	return it != s_Map.end() ? it->second : (UChar)0;
}

} // namespace

void Decode(UString& str, int opt, bool unescape)
{
	// (opt <= 0 || opt > 3) : Do nothing.
	// (opt == 1)            : Decode both numeric character references and character entity references.
	// (opt == 2)            : Decode only numeric character references.
	// (opt == 3)            : Decode only character entity references.

	// (unescape == true)    : Unescape any \uXXXX or \UXXXXXXXX unicode code points.

	if (opt >= 1 && opt <= 3)
	{
		UString::size_type start = 0;

		while ((start = str.find(USTR('&'), start)) != UString::npos)
		{
			UString::size_type end, pos;

			if ((end = str.find(USTR(';'), start)) == UString::npos) break;
			pos = start + 1;

			if (pos == end)  // &; - skip
			{
				start = end + 1;
				continue;
			}
			else if ((end - pos) > 10)  // name (or number) is too long
			{
				++start;
				continue;
			}

			if (str[pos] == USTR('#'))  // Numeric character reference
			{
				if (opt == 3 ||    // Decode only character entity references,
					++pos == end)  // &#; - skip
				{
					start = end + 1;
					continue;
				}

				int base;
				if (str[pos] == USTR('x') || str[pos] == USTR('X'))
				{
					if (++pos == end)  // &#x; or &#X; - skip
					{
						start = end + 1;
						continue;
					}
					base = 16;
				}
				else
				{
					base = 10;
				}

				UString num(str, pos, end - pos);
				UChar* pch = nullptr;
				errno = 0;
				long ch = wcstol(num.c_str(), &pch, base);
				if (pch == nullptr || *pch != USTR('\0') || errno == ERANGE || ch <= 0 || ch >= 0xFFFE)  // invalid character
				{
					start = pos;
					continue;
				}
				str.replace(start, end - start + 1, 1, (UChar)ch);
				++start;
			}
			else  // Character entity reference
			{
				if (opt == 2)  // Decode only numeric character references - skip
				{
					start = end + 1;
					continue;
				}

				UString name(str, pos, end - pos);

				UChar ch = GetEntityChar(name);
				if (ch)
				{
					str.replace(start, end - start + 1, 1, ch);
				}
				++start;
			}
		}
	}

	if (unescape)
	{
		size_t len = 0;
		size_t pos = -1;
		while ((pos = str.find(USTR('\\'), ++pos)) != UString::npos)
		{
			switch (str[pos + 1])
			{
			case USTR('u'): len = 4; break;
			case USTR('U'): len = 8; break;
			default: continue;
			}

			UString num(str, pos + 2, len);
			UChar* pch = nullptr;
			errno = 0;
			long ch = wcstol(num.c_str(), &pch, 16);  // code points use hexidecimal format
			if (pch == nullptr || *pch != USTR('\0') || errno == ERANGE || ch <= 0 || ch >= 0xFFFE)  // invalid character
			{
				continue;
			}
			str.replace(pos, len + 2, 1, (UChar)ch);
		}
	}
}

} // namespace CharacterEntityReference
