/*
web[0] SiteA   wallet 10%, max 3000
               fees  [0] delivery 4000 free from 50000   [1] handling 1500 free from 40000, checked before the discount
  discounts  [0] EXTRA5  percent 5, extra, minOrder 30000, cap 10000
             [1] FLAT50  flat 5000, minOrder 30000, cap INF
  listings   [0] Paracetamol (medicine 0)  packs {10, 2500, 10} {15, 3650, 10}  eligible [0, 1]   {size, price, default discount %}
             [1] Vitamin C   (medicine 1)  packs {30, 21000, 10} {60, 42000, 20}  eligible [0]
             [2] Crocin      (medicine 2)  packs {10, 3000, 0}                    eligible []
web[1] SiteB   wallet 5%, max 10000
               fees  [0] delivery 3000 free from 40000   [1] packing 500 never free
  discounts  [0] NEW20   percent 20, not extra (replaces the default discount), minOrder 0, cap 6000
  listings   [0] Paracetamol (medicine 0)  packs {10, 1500, 5}    eligible [0]
             [1] Vitamin C   (medicine 1)  packs {30, 30000, 5}   eligible [0]
             [2] Dolo        (medicine 3)  packs {15, 2800, 10}   eligible [0]
wants[0] = [ Paracetamol 60 ]
wants[1] = [ Vitamin C 60 ]
wants[2] = [ Crocin 20, Dolo 15 ]        two options, exactly one is bought
*/

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using namespace std;

typedef long long ll;
const ll INF = LLONG_MAX / 4;                      // also what "no limit" is stored as
const ll MAX_UNITS = 100000;                       // biggest pack size or quantity accepted
const int MAX_SHOWN = 10;                          // most tied carts printed, all of them are counted

struct Pack { ll size, price, defaultDiscount; };  // price is before the default discount, a percent (0-100) that is always taken off
struct Discount { string name; bool percent, extra; ll minOrder, value, cap; };   // percent: value is 0-100; cap INF = no upper limit; extra (percent only): adds to the default discount of its items, else replaces it
struct Listing { int med; vector<Pack> packs; vector<int> eligible; };
struct Fee { string name; ll fee, freeFrom; bool beforeDiscount; };   // freeFrom INF = never free; beforeDiscount: free-from tested on the items, not after the discount
struct Wallet { ll percent = 0, max = 0; };        // takes up to percent % of the cart value after discounts, at most max; 0 = no wallet
struct Website {
	string name;
	Wallet wallet;
	vector<Fee> fees;                              // delivery, handling, packing ... whatever the website charges
	vector<Discount> discounts;
	vector<Listing> listings;
};

//alternatives
struct Option { int med; ll qty; };
typedef vector<Option> Want;                       // swappable options, exactly one is bought

//search
struct Cand { int site, listing, pack; ll size, price; };   // one pack size of a medicine on sale
struct Buy { int site, listing, pack; ll count; };
struct Sums { ll money = 0, defaults = 0, pct = 0; };   // money: price of some items; defaults: money x default discount %; pct: money x the % a discount takes
struct Bill { ll items, defaultDiscount, discount, wallet, total; int discountNo; };   // defaultDiscount: of the items no discount covers; discount: the discount plus the default discount of the items it covers
struct Found { vector<Buy> cart; vector<int> pick; };   // a finished cart and the option picked for each want

vector<Website> web;
vector<Want> wants;
vector<string> medName;
map<string, int> medId;
vector<vector<Cand> > cand;                        // per medicine: every pack on sale

vector<int> pick;                                  // option picked for each want
vector<Option> tasks;                              // what to buy: the picked option of each want
vector<Sums> bought;                               // per website: everything the cart buys there
vector<vector<Sums> > elig;                        // per website, per discount: the eligible items
vector<Buy> cart;
ll bestTotal = INF, cartsChecked = 0, cartsTied = 0;   // cartsTied: how many carts cost exactly bestTotal
vector<Found> bestCarts;                           // up to MAX_SHOWN of them, in the order found

void fail(const string& why, int line = 0) {
	cerr << "Input problem" << (line ? " (line " + to_string(line) + ")" : "") << ": " << why << "\n";
	exit(1);
}

int medicine(const string& name) {
	if (!medId.count(name)) {
		medId[name] = medName.size();
		medName.push_back(name);
	}
	return medId[name];
}

string rs(ll paise) {
	char buf[32];
	snprintf(buf, sizeof buf, "%lld.%02lld", paise / 100, paise % 100);
	return buf;
}

string fee(ll paise) {
	return paise ? "+" + rs(paise) : string("free");
}

ll feeFor(const Fee& f, ll items, ll net) {
	return (f.beforeDiscount ? items : net) >= f.freeFrom ? 0 : f.fee;
}

// Cheapest bill of one website: default discounts, then the best discount (or none), then the wallet on what is left, then fees.
Bill billFor(int w, const Sums& all, const vector<Sums>& E) {
	Bill best = {0, 0, 0, 0, 0, -1};
	ll S = all.money;
	if (S == 0) return best;                       // nothing bought here, no fees
	const Website& site = web[w];
	best.total = INF;
	for (int d = -1; d < (int)site.discounts.size(); d++) {
		ll kept = all.defaults, alone = all.defaults, discount = 0;   // money x the default discount %: kept = what still applies, alone = on the items the discount does not cover
		if (d >= 0) {
			const Discount& D = site.discounts[d];
			const Sums& e = E[d];
			if (e.money - e.defaults / 100 < D.minOrder) continue;   // the minimum counts the eligible items after their default discount
			if (D.percent) {
				alone -= e.defaults;               // its items show the default discount and the discount as one figure
				if (!D.extra) kept -= e.defaults;  // it replaces the default discount of its items
				discount = min(e.pct / 100, D.cap);
			} else {
				discount = min(min(D.value, D.cap), S - kept / 100);   // flat: comes off the whole cart, not per item
			}
		}
		ll defaultDiscount = kept / 100;
		ll net = S - defaultDiscount - discount;
		ll wallet = min(net * site.wallet.percent / 100, site.wallet.max);
		ll fees = 0;
		for (const Fee& f : site.fees) fees += feeFor(f, S, net);   // free-from is tested before the wallet
		if (net - wallet + fees < best.total) {
			Bill b = {S, alone / 100, defaultDiscount + discount - alone / 100, wallet, net - wallet + fees, d};
			best = b;
		}
	}
	return best;
}

// The percent that discount D takes off a pack whose default discount is `def`. An extra one never goes past 100% in all.
ll takes(const Discount& D, ll def) {
	return !D.percent ? 0 : D.extra ? min(D.value, 100 - def) : D.value;
}

// The percent that is off a pack in all: its default discount, with the discount used (if it covers the pack) added to it or put in its place.
ll offIn(const Pack& p, const Discount* D) {
	if (!D) return p.defaultDiscount;
	return D->extra ? p.defaultDiscount + takes(*D, p.defaultDiscount) : takes(*D, p.defaultDiscount);
}

void put(int site, int listing, int pack, ll money) {
	const Listing& L = web[site].listings[listing];
	ll def = L.packs[pack].defaultDiscount;
	bought[site].money += money;
	bought[site].defaults += money * def;
	for (int d : L.eligible) {
		Sums& s = elig[site][d];
		s.money += money;
		s.defaults += money * def;
		s.pct += money * takes(web[site].discounts[d], def);
	}
}

void evaluate() {
	cartsChecked++;
	ll total = 0;
	for (int w = 0; w < (int)web.size(); w++) total += billFor(w, bought[w], elig[w]).total;
	if (total > bestTotal) return;
	if (total < bestTotal) {                       // cheaper than every cart so far: forget the earlier ones
		bestTotal = total;
		cartsTied = 0;
		bestCarts.clear();
	}
	cartsTied++;
	if ((int)bestCarts.size() < MAX_SHOWN) bestCarts.push_back({cart, pick});
}

void buyTask(int t);

// Try every count of pack type c, so that the packs of task t cover `left` more. The last pack may go over.
void buyPacks(int t, int c, ll left) {
	if (left <= 0) { buyTask(t + 1); return; }
	const vector<Cand>& cs = cand[tasks[t].med];
	if (c == (int)cs.size()) return;
	const Cand& k = cs[c];
	ll most = (left + k.size - 1) / k.size;        // this many packs cover `left` alone, more are never needed
	for (ll n = 0; n <= most; n++) {
		if (n > 0) {
			put(k.site, k.listing, k.pack, n * k.price);
			cart.push_back({k.site, k.listing, k.pack, n});
		}
		buyPacks(t, c + 1, left - n * k.size);
		if (n > 0) {
			cart.pop_back();
			put(k.site, k.listing, k.pack, -n * k.price);
		}
	}
}

void buyTask(int t) {
	if (t == (int)tasks.size()) evaluate();
	else buyPacks(t, 0, tasks[t].qty);
}

void chooseOption(int wi) {
	if (wi == (int)wants.size()) {
		buyTask(0);
		return;
	}
	for (int o = 0; o < (int)wants[wi].size(); o++) {
		pick[wi] = o;
		tasks[wi] = wants[wi][o];
		chooseOption(wi + 1);
	}
}

// ---- reading the input file: a small JSON reader ----

struct Json {
	enum Kind { NUL, NUM, STR, ARR, OBJ, BOOL } kind;
	string key;                                    // its name inside the { } it sits in
	string text;                                   // a string's value, a number as written, or true / false
	vector<string> keys;                           // OBJ: the member names, items[i] belongs to keys[i]
	vector<Json> items;                            // ARR: the elements, OBJ: the values
	int line;
	Json() : kind(NUL), line(0) {}
};

string src;                                        // the whole input file
size_t pos = 0;
int lineNo = 1;

void skip() {                                      // spaces and new lines
	while (pos < src.size() && isspace((unsigned char)src[pos])) {
		if (src[pos] == '\n') lineNo++;
		pos++;
	}
}

string readString() {                              // pos is on the opening quote
	string out;
	pos++;
	while (pos < src.size() && src[pos] != '"' && src[pos] != '\n') {
		if (src[pos] == '\\') {
			pos++;
			if (pos >= src.size() || (src[pos] != '"' && src[pos] != '\\')) fail("after a backslash only \\\" and \\\\ are allowed", lineNo);
		}
		out += src[pos++];
	}
	if (pos >= src.size() || src[pos] != '"') fail("the text in quotes is not closed", lineNo);
	pos++;
	return out;
}

Json readValue() {
	skip();
	Json j;
	j.line = lineNo;
	if (pos >= src.size()) fail("the file ends before the data is complete", lineNo);
	char c = src[pos];
	if (c == '{' || c == '[') {
		char close = c == '{' ? '}' : ']';
		j.kind = c == '{' ? Json::OBJ : Json::ARR;
		pos++;
		skip();
		bool empty = pos < src.size() && src[pos] == close;
		if (empty) pos++;
		while (!empty) {
			string key;
			if (j.kind == Json::OBJ) {
				if (pos >= src.size() || src[pos] != '"') fail("expected a name in quotes", lineNo);
				key = readString();
				if (find(j.keys.begin(), j.keys.end(), key) != j.keys.end()) fail("\"" + key + "\" is written twice in the same { }", lineNo);
				skip();
				if (pos >= src.size() || src[pos] != ':') fail("expected ':' after \"" + key + "\"", lineNo);
				pos++;
				j.keys.push_back(key);
			}
			j.items.push_back(readValue());
			j.items.back().key = key;
			skip();
			if (pos < src.size() && src[pos] == ',') {
				int commaLine = lineNo;
				pos++;
				skip();
				if (pos < src.size() && src[pos] == close) fail("remove the comma after the last item", commaLine);
				continue;
			}
			if (pos < src.size() && src[pos] == close) { pos++; break; }
			fail(string("expected ',' or '") + close + "'", lineNo);
		}
	} else if (c == '"') {
		j.kind = Json::STR;
		j.text = readString();
	} else if (c == '-' || isdigit((unsigned char)c)) {
		size_t end = src.find_first_not_of("0123456789+-.eE", pos);
		if (end == string::npos) end = src.size();
		j.kind = Json::NUM;
		j.text = src.substr(pos, end - pos);
		pos = end;
	} else if (src.compare(pos, 4, "null") == 0) {
		pos += 4;
	} else if (src.compare(pos, 4, "true") == 0 || src.compare(pos, 5, "false") == 0) {
		j.kind = Json::BOOL;
		j.text = c == 't' ? "true" : "false";
		pos += j.text.size();
	} else {
		fail(string("unexpected '") + c + "'", lineNo);
	}
	return j;
}

// ---- turning the JSON into websites and wants ----

const Json* opt(const Json& o, const string& key) {          // null when the key is left out (or written as null)
	for (size_t i = 0; i < o.keys.size(); i++)
		if (o.keys[i] == key && o.items[i].kind != Json::NUL) return &o.items[i];
	return nullptr;
}

const Json& req(const Json& o, const string& key, const string& what) {
	const Json* v = opt(o, key);
	if (!v) fail(what + " needs \"" + key + "\"", o.line);
	return *v;
}

void onlyKeys(const Json& o, const string& what, const vector<string>& allowed) {   // a typo must not pass as "left out"
	for (const string& k : o.keys) {
		if (find(allowed.begin(), allowed.end(), k) != allowed.end()) continue;
		string list;
		for (const string& a : allowed) list += (list.empty() ? "" : ", ") + a;
		fail("unknown \"" + k + "\" in " + what + " (allowed: " + list + ")", o.line);
	}
}

void expect(const Json& v, Json::Kind kind, const string& message) {
	if (v.kind != kind) fail(message, v.line);
}

string asText(const Json& v) {
	if (v.kind != Json::STR || v.text.empty()) fail("\"" + v.key + "\" must be text in quotes (not empty)", v.line);
	return v.text;
}

bool asBool(const Json& v) {
	if (v.kind != Json::BOOL) fail("\"" + v.key + "\" must be true or false", v.line);
	return v.text == "true";
}

ll asWhole(const Json& v, ll lo, ll hi) {
	bool ok = v.kind == Json::NUM && v.text.size() <= 9 && v.text.find_first_not_of("0123456789") == string::npos;
	ll n = ok ? stoll(v.text) : -1;
	if (n < lo || n > hi) fail("\"" + v.key + "\" must be a whole number from " + to_string(lo) + " to " + to_string(hi), v.line);
	return n;
}

ll asMoney(const Json& v) {                        // rupees with up to 2 decimals -> paise, without floating point
	string t = v.kind == Json::NUM ? v.text : "?";
	size_t dot = t.find('.');
	string rupees = t.substr(0, dot), paise = dot == string::npos ? "" : t.substr(dot + 1);
	bool ok = !rupees.empty() && rupees.size() <= 9 && rupees.find_first_not_of("0123456789") == string::npos
	       && paise.size() <= 2 && paise.find_first_not_of("0123456789") == string::npos && (dot == string::npos || !paise.empty());
	if (!ok) fail("\"" + v.key + "\" must be an amount like 25 or 36.50 (not negative, at most 2 decimals)", v.line);
	paise.resize(2, '0');
	return stoll(rupees) * 100 + stoll(paise);
}

Fee readFee(const Json& j) {
	expect(j, Json::OBJ, "each fee must be written as { \"name\": ..., \"fee\": ..., \"freeFrom\": ... }");
	onlyKeys(j, "a fee", {"name", "fee", "freeFrom", "checkOn"});
	Fee f = {asText(req(j, "name", "a fee")), 0, INF, false};   // "freeFrom" left out: never free
	f.fee = asMoney(req(j, "fee", "a fee"));
	if (const Json* x = opt(j, "freeFrom")) f.freeFrom = asMoney(*x);
	if (const Json* x = opt(j, "checkOn")) {       // left out: after the discount
		if (x->kind != Json::STR || (x->text != "beforeDiscount" && x->text != "afterDiscount"))
			fail("\"checkOn\" must be \"beforeDiscount\" or \"afterDiscount\"", x->line);
		f.beforeDiscount = x->text == "beforeDiscount";
	}
	return f;
}

Wallet readWallet(const Json& j) {
	expect(j, Json::OBJ, "\"wallet\" must be written as { \"percent\": ..., \"max\": ... }");
	onlyKeys(j, "a wallet", {"percent", "max"});
	Wallet w;
	w.percent = asWhole(req(j, "percent", "a wallet"), 0, 100);
	w.max = asMoney(req(j, "max", "a wallet"));
	return w;
}

Discount readDiscount(const Json& j) {
	expect(j, Json::OBJ, "each discount must be written as { ... }");
	onlyKeys(j, "a discount", {"name", "type", "value", "extra", "minOrder", "maxDiscount"});
	Discount d;
	d.name = asText(req(j, "name", "a discount"));
	const Json& type = req(j, "type", "a discount");
	if (type.kind != Json::STR || (type.text != "percent" && type.text != "flat")) fail("\"type\" must be \"percent\" or \"flat\"", type.line);
	d.percent = type.text == "percent";
	const Json& value = req(j, "value", "a discount");
	d.value = d.percent ? asWhole(value, 0, 100) : asMoney(value);
	d.extra = true;                                // left out: on top of the default discount
	if (const Json* x = opt(j, "extra")) {
		d.extra = asBool(*x);
		if (!d.percent && !d.extra) fail("\"extra\" cannot be false on a flat discount, it comes off the whole cart", x->line);
	}
	d.minOrder = 0;                                // left out: no minimum
	if (const Json* x = opt(j, "minOrder")) d.minOrder = asMoney(*x);
	d.cap = INF;                                   // left out: no upper limit
	if (const Json* x = opt(j, "maxDiscount")) d.cap = asMoney(*x);
	return d;
}

Listing readMedicine(const Json& j, const Website& s) {
	expect(j, Json::OBJ, "each medicine must be written as { ... }");
	onlyKeys(j, "a medicine", {"name", "defaultDiscount", "packs", "eligibleFor"});
	Listing l;
	string name = asText(req(j, "name", "a medicine"));
	l.med = medicine(name);
	ll medicineDefault = 0;                        // left out: no default discount
	if (const Json* x = opt(j, "defaultDiscount")) medicineDefault = asWhole(*x, 0, 100);
	const Json& packs = req(j, "packs", "\"" + name + "\"");
	expect(packs, Json::ARR, "\"packs\" must be a list [ ... ]");
	if (packs.items.empty()) fail("\"" + name + "\" needs at least one pack", packs.line);
	for (const Json& p : packs.items) {
		expect(p, Json::OBJ, "each pack must be written as { \"size\": ..., \"price\": ... }");
		onlyKeys(p, "a pack", {"size", "price", "defaultDiscount"});
		Pack pk;
		pk.size = asWhole(req(p, "size", "a pack"), 1, MAX_UNITS);
		const Json& price = req(p, "price", "a pack");
		pk.price = asMoney(price);
		if (pk.price == 0) fail("\"price\" must be above 0", price.line);
		pk.defaultDiscount = medicineDefault;      // a pack may have its own
		if (const Json* x = opt(p, "defaultDiscount")) pk.defaultDiscount = asWhole(*x, 0, 100);
		l.packs.push_back(pk);
	}
	vector<int> ids;
	if (const Json* e = opt(j, "eligibleFor")) {
		expect(*e, Json::ARR, "\"eligibleFor\" must be a list of discount names [ ... ]");
		for (const Json& n : e->items) {
			int found = -1;
			string names;
			for (size_t i = 0; i < s.discounts.size(); i++) {
				if (n.kind == Json::STR && s.discounts[i].name == n.text) found = (int)i;
				names += (names.empty() ? "" : ", ") + s.discounts[i].name;
			}
			if (found < 0) fail("\"eligibleFor\" names \"" + n.text + "\", but " + s.name + " has no discount with that name (it has: "
			                    + (names.empty() ? string("none") : names) + ")", n.line);
			ids.push_back(found);
		}
	}
	sort(ids.begin(), ids.end());                  // a repeated name would count the price twice
	ids.erase(unique(ids.begin(), ids.end()), ids.end());
	l.eligible = ids;
	return l;
}

void readWebsite(const Json& j, Website& s) {
	expect(j, Json::OBJ, "each website must be written as { ... }");
	onlyKeys(j, "a website", {"name", "wallet", "fees", "discounts", "medicines"});
	s.name = asText(req(j, "name", "a website"));
	if (const Json* x = opt(j, "wallet")) s.wallet = readWallet(*x);
	if (const Json* fs = opt(j, "fees")) {
		expect(*fs, Json::ARR, "\"fees\" must be a list [ ... ]");
		for (const Json& x : fs->items) {
			s.fees.push_back(readFee(x));
			for (size_t i = 0; i + 1 < s.fees.size(); i++)
				if (s.fees[i].name == s.fees.back().name) fail(s.name + " has two fees called \"" + s.fees.back().name + "\"", x.line);
		}
	}
	if (const Json* ds = opt(j, "discounts")) {
		expect(*ds, Json::ARR, "\"discounts\" must be a list [ ... ]");
		for (const Json& d : ds->items) {
			s.discounts.push_back(readDiscount(d));
			for (size_t i = 0; i + 1 < s.discounts.size(); i++)
				if (s.discounts[i].name == s.discounts.back().name) fail(s.name + " has two discounts called \"" + s.discounts.back().name + "\"", d.line);
		}
	}
	const Json& medicines = req(j, "medicines", "\"" + s.name + "\"");
	expect(medicines, Json::ARR, "\"medicines\" must be a list [ ... ]");
	for (const Json& m : medicines.items) s.listings.push_back(readMedicine(m, s));
}

Option readOption(const Json& j, const string& what) {
	Option o;
	o.med = medicine(asText(req(j, "medicine", what)));
	o.qty = asWhole(req(j, "quantity", what), 1, MAX_UNITS);
	return o;
}

Want readWant(const Json& j) {
	expect(j, Json::OBJ, "each want must be written as { \"medicine\": ..., \"quantity\": ... }");
	onlyKeys(j, "a want", {"medicine", "quantity", "alternatives"});
	Want w;
	w.push_back(readOption(j, "a want"));
	if (const Json* alt = opt(j, "alternatives")) {
		expect(*alt, Json::ARR, "\"alternatives\" must be a list [ ... ]");
		for (const Json& a : alt->items) {
			expect(a, Json::OBJ, "each alternative must be written as { \"medicine\": ..., \"quantity\": ... }");
			onlyKeys(a, "an alternative", {"medicine", "quantity"});
			w.push_back(readOption(a, "an alternative"));
		}
	}
	return w;
}

ll rowPrice(const Buy& b) { return b.count * web[b.site].listings[b.listing].packs[b.pack].price; }

// Prints what a finished cart fills each want with, then the bill of every website it buys from.
void showCart(const Found& f) {
	for (int i = 0; i < (int)wants.size(); i++) {
		const Option& o = wants[i][f.pick[i]];
		cout << "Want " << i + 1 << ": " << medName[o.med] << " " << o.qty << "\n";
	}

	for (const Buy& b : f.cart) put(b.site, b.listing, b.pack, rowPrice(b));
	for (int w = 0; w < (int)web.size(); w++) {
		if (bought[w].money == 0) continue;
		cout << "\n" << web[w].name << "\n";
		Bill bl = billFor(w, bought[w], elig[w]);
		const Discount* used = bl.discountNo >= 0 ? &web[w].discounts[bl.discountNo] : nullptr;
		for (const Buy& b : f.cart) {
			if (b.site != w) continue;
			const Listing& l = web[w].listings[b.listing];
			const Pack& p = l.packs[b.pack];
			bool covered = used && find(l.eligible.begin(), l.eligible.end(), bl.discountNo) != l.eligible.end();
			cout << "  " << medName[l.med] << ": " << b.count << " x " << p.size << " @ " << rs(p.price)
			     << " = " << rs(rowPrice(b)) << "  (" << offIn(p, covered ? used : nullptr) << "% off)\n";
		}
		cout << "  items     " << rs(bl.items) << "\n";
		if (bl.defaultDiscount > 0) cout << "  default   -" << rs(bl.defaultDiscount) << "  (default discounts)\n";
		if (used) {
			bool capped = used->percent && elig[w][bl.discountNo].pct / 100 > used->cap;
			cout << "  discount  -" << rs(bl.discount) << "  (" << used->name << (capped ? ", capped" : "") << ")\n";
		}
		if (bl.wallet > 0)
			cout << "  wallet    -" << rs(bl.wallet) << "  (" << web[w].wallet.percent << "%, up to " << rs(web[w].wallet.max) << ")\n";
		for (const Fee& f : web[w].fees)
			cout << "  " << f.name << string(f.name.size() < 8 ? 8 - f.name.size() : 0, ' ') << "  " << fee(feeFor(f, bl.items, bl.items - bl.defaultDiscount - bl.discount)) << "\n";
		cout << "  bill      " << rs(bl.total) << "\n";
	}
	for (const Buy& b : f.cart) put(b.site, b.listing, b.pack, -rowPrice(b));   // empty again for the next cart
}

int main(int argc, char** argv) {
	if (argc != 2) {
		cerr << "Usage: " << argv[0] << " <input file>.json\n";
		return 1;
	}
	ifstream file(argv[1]);
	if (!file) fail(string("cannot open ") + argv[1]);
	ostringstream text;
	text << file.rdbuf();
	src = text.str();

	Json root = readValue();
	skip();
	if (pos < src.size()) fail("unexpected text after the end of the data", lineNo);
	expect(root, Json::OBJ, "the file must be written as { \"websites\": [ ... ], \"wants\": [ ... ] }");
	onlyKeys(root, "the file", {"websites", "wants"});

	const Json& sites = req(root, "websites", "the file");
	expect(sites, Json::ARR, "\"websites\" must be a list [ ... ]");
	if (sites.items.empty()) fail("\"websites\" needs at least one website", sites.line);
	web.resize(sites.items.size());
	for (size_t i = 0; i < web.size(); i++) readWebsite(sites.items[i], web[i]);

	const Json& wantList = req(root, "wants", "the file");
	expect(wantList, Json::ARR, "\"wants\" must be a list [ ... ]");
	if (wantList.items.empty()) fail("\"wants\" needs at least one want", wantList.line);
	for (const Json& u : wantList.items) wants.push_back(readWant(u));

	cand.assign(medName.size(), vector<Cand>());
	for (int w = 0; w < (int)web.size(); w++)
		for (int l = 0; l < (int)web[w].listings.size(); l++)
			for (int p = 0; p < (int)web[w].listings[l].packs.size(); p++) {
				const Pack& pk = web[w].listings[l].packs[p];
				cand[web[w].listings[l].med].push_back({w, l, p, pk.size, pk.price});
			}

	pick.assign(wants.size(), 0);
	tasks.resize(wants.size());
	bought.assign(web.size(), Sums());
	elig.resize(web.size());
	for (int w = 0; w < (int)web.size(); w++) elig[w].assign(web[w].discounts.size(), Sums());

	chooseOption(0);

	if (bestTotal == INF) {
		cout << "No cart is possible.\n";
		for (int i = 0; i < (int)wants.size(); i++) {
			bool ok = false;
			for (const Option& o : wants[i]) ok = ok || !cand[o.med].empty();
			if (ok) continue;
			cout << "Want " << i + 1 << " cannot be filled:\n";
			for (const Option& o : wants[i]) cout << "  " << medName[o.med] << " " << o.qty << ": no website sells it\n";
		}
		return 2;
	}

	cout << "Cheapest total: " << rs(bestTotal) << "\n";
	if (cartsTied > 1) {
		cout << cartsTied << " carts cost exactly this much";
		if (cartsTied > MAX_SHOWN) cout << "; showing " << MAX_SHOWN << " of them";
		cout << ":\n";
	}
	for (int i = 0; i < (int)bestCarts.size(); i++) {
		cout << "\n";
		if (cartsTied > 1) cout << "Option " << i + 1 << "\n";
		showCart(bestCarts[i]);
	}
	cout << "\n(carts checked: " << cartsChecked << ")\n";
	return 0;
}
