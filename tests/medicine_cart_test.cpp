#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
using namespace std;

typedef long long ll;

// ---- running the program and reading its report ----

string programPath = "./medicine_cart";

struct Buy { string med; ll count, size, price, amount, off; };   // off: the percent shown as "(25% off)"
struct SiteBill {
	string name, discountName;                     // discountName is empty when no discount was used
	vector<Buy> buys;
	ll items, defaultDiscount, discount, wallet, bill;   // defaultDiscount and wallet are 0 when the bill has no such line
	vector<pair<string, ll> > fees;                // every fee line of the bill: its name and what is charged
	SiteBill() : items(0), defaultDiscount(0), discount(0), wallet(0), bill(0) {}
};
struct Cart {                                      // one cart as the program printed it
	vector<pair<string, ll> > picks;               // the option bought for each want
	vector<SiteBill> sites;
	const SiteBill* site(const string& name) const {
		for (size_t i = 0; i < sites.size(); i++)
			if (sites[i].name == name) return &sites[i];
		return nullptr;
	}
};
struct Report {
	int exitCode;
	string text;
	ll total, carts, tied;                         // tied: how many carts cost exactly `total`
	vector<Cart> shown;                            // the carts printed, in the order the program found them
	Report() : exitCode(-1), total(0), carts(0), tied(0) {}
	const SiteBill* site(const string& name) const { return shown.empty() ? nullptr : shown[0].site(name); }   // in the first cart
};

const ll MAX_SHOWN = 10;                           // the most tied carts the program prints

string rupees(ll paise) {
	char buf[32];
	snprintf(buf, sizeof buf, "%lld.%02lld", paise / 100, paise % 100);
	return buf;
}

ll paiseOf(string text) {                          // "418.00", "+40.00" or "-42.00"
	if (text[0] == '+' || text[0] == '-') text = text.substr(1);
	size_t dot = text.find('.');
	return stoll(text.substr(0, dot)) * 100 + stoll(text.substr(dot + 1));
}

ll feeOf(const string& text) { return text == "free" ? 0 : paiseOf(text); }

bool startsWith(const string& s, const string& prefix) { return s.compare(0, prefix.size(), prefix) == 0; }

string valueOf(const string& line, size_t keyLength) {   // "items     420.00" -> "420.00"
	size_t i = keyLength;
	while (i < line.size() && line[i] == ' ') i++;
	return line.substr(i);
}

Cart& lastCart(Report& r) {                        // a single cheapest cart is printed without an "Option" line
	if (r.shown.empty()) r.shown.push_back(Cart());
	return r.shown.back();
}

Report readReport(const string& text, int code) {
	Report r;
	r.text = text;
	r.exitCode = code;
	if (code != 0) return r;
	r.tied = 1;                                    // no "carts cost exactly this much" line means one cheapest cart
	istringstream in(text);
	string line;
	while (getline(in, line)) {
		if (line.empty()) continue;
		if (startsWith(line, "Cheapest total: ")) r.total = paiseOf(line.substr(16));
		else if (startsWith(line, "(carts checked: ")) r.carts = stoll(line.substr(16));
		else if (line.find(" carts cost exactly this much") != string::npos) r.tied = stoll(line);   // "3 carts cost exactly this much:"
		else if (startsWith(line, "Option ")) {
			if (stoll(line.substr(7)) != (ll)r.shown.size() + 1) throw 1;   // the options are numbered 1, 2, 3 ...
			r.shown.push_back(Cart());
		}
		else if (startsWith(line, "Want ")) {
			string rest = line.substr(line.find(": ") + 2);
			size_t space = rest.rfind(' ');
			lastCart(r).picks.push_back(make_pair(rest.substr(0, space), stoll(rest.substr(space + 1))));
		}
		else if (line[0] != ' ') {
			lastCart(r).sites.push_back(SiteBill());
			lastCart(r).sites.back().name = line;
		}
		else {
			if (lastCart(r).sites.empty()) throw 1;
			SiteBill& s = lastCart(r).sites.back();
			string t = line.substr(2);
			if (t.find(" @ ") != string::npos) {   // "Vitamin C: 2 x 30 @ 210.00 = 420.00  (25% off)"
				Buy b;
				size_t colon = t.find(": ");
				b.med = t.substr(0, colon);
				istringstream parts(t.substr(colon + 2));
				string times, at, price, equals, amount, rest;
				parts >> b.count >> times >> b.size >> at >> price >> equals >> amount;
				getline(parts, rest);
				size_t open = rest.find('(');
				if (open == string::npos) throw 1;
				b.off = stoll(rest.substr(open + 1));
				if (rest.substr(open) != "(" + to_string(b.off) + "% off)") throw 1;   // every row says how much is off the medicine, in these words
				b.price = paiseOf(price);
				b.amount = paiseOf(amount);
				s.buys.push_back(b);
			}
			else if (startsWith(t, "items")) s.items = paiseOf(valueOf(t, 5));
			else if (startsWith(t, "default")) {    // "default   -42.00  (default discounts)"
				string v = valueOf(t, 7);
				s.defaultDiscount = paiseOf(v.substr(0, v.find(' ')));
			}
			else if (startsWith(t, "discount")) {  // "discount  -42.00  (SAVE10)" or "(SAVE10, capped)"
				string v = valueOf(t, 8);
				s.discount = paiseOf(v.substr(0, v.find(' ')));
				size_t open = v.find('(');
				s.discountName = v.substr(open + 1, v.find_first_of(",)", open) - open - 1);
			}
			else if (startsWith(t, "wallet")) {    // "wallet    -50.00  (10%, up to 50.00)"
				string v = valueOf(t, 6);
				s.wallet = paiseOf(v.substr(0, v.find(' ')));
			}
			else if (startsWith(t, "bill")) s.bill = paiseOf(valueOf(t, 4));
			else {                                 // a fee: "delivery  +40.00" or "Packing fee  free"
				size_t space = t.rfind(' ');
				string name = t.substr(0, space);
				while (!name.empty() && name[name.size() - 1] == ' ') name.erase(name.size() - 1);
				if (space == string::npos || name.empty()) throw 1;
				s.fees.push_back(make_pair(name, feeOf(t.substr(space + 1))));
			}
		}
	}
	if (r.shown.empty()) throw 1;
	return r;
}

string signature(const Cart& c) {                  // the same cart always prints the same way
	string s;
	for (size_t i = 0; i < c.picks.size(); i++) s += c.picks[i].first + " " + to_string(c.picks[i].second) + ";";
	for (size_t i = 0; i < c.sites.size(); i++) {
		s += "|" + c.sites[i].name;
		for (size_t k = 0; k < c.sites[i].buys.size(); k++) {
			const Buy& b = c.sites[i].buys[k];
			s += ";" + b.med + " " + to_string(b.count) + "x" + to_string(b.size) + "@" + to_string(b.price);
		}
	}
	return s;
}

// What must hold for every cart the program prints, whatever the input.
vector<string> problems(const Report& r) {
	vector<string> bad;
	if (r.exitCode != 0) return bad;
	if ((ll)r.shown.size() != min(r.tied, MAX_SHOWN))
		bad.push_back("the report says " + to_string(r.tied) + " carts tie and shows " + to_string(r.shown.size()) + ", expected " + to_string(min(r.tied, MAX_SHOWN)));
	for (size_t c = 0; c < r.shown.size(); c++) {
		const Cart& cart = r.shown[c];
		const string who = r.shown.size() > 1 ? "option " + to_string(c + 1) + ": " : "";
		ll sum = 0;
		map<string, ll> bought, need, biggest;     // biggest: the largest pack bought of each medicine
		for (size_t i = 0; i < cart.sites.size(); i++) {
			const SiteBill& s = cart.sites[i];
			ll lines = 0;
			for (size_t k = 0; k < s.buys.size(); k++) {
				const Buy& b = s.buys[k];
				lines += b.amount;
				bought[b.med] += b.count * b.size;
				biggest[b.med] = max(biggest[b.med], b.size);
				if (b.count * b.price != b.amount) bad.push_back(who + s.name + ": the " + b.med + " line does not multiply out");
				if (b.off > 100) bad.push_back(who + s.name + ": the " + b.med + " line says " + to_string(b.off) + "% off");
			}
			if (lines != s.items) bad.push_back(who + s.name + ": the lines add up to " + rupees(lines) + " but items says " + rupees(s.items));
			ll fees = 0;
			for (size_t e = 0; e < s.fees.size(); e++) fees += s.fees[e].second;
			if (s.items - s.defaultDiscount - s.discount - s.wallet + fees != s.bill) bad.push_back(who + s.name + ": items - default - discount - wallet + fees is not the bill");
			sum += s.bill;
		}
		if (sum != r.total) bad.push_back(who + "the bills add up to " + rupees(sum) + " but the total says " + rupees(r.total));
		for (size_t i = 0; i < cart.picks.size(); i++) need[cart.picks[i].first] += cart.picks[i].second;
		for (map<string, ll>::const_iterator it = bought.begin(); it != bought.end(); ++it)
			if (!need.count(it->first)) bad.push_back(who + it->first + " is bought but not wanted");
		for (map<string, ll>::const_iterator it = need.begin(); it != need.end(); ++it) {
			ll got = bought[it->first], extra = got - it->second;
			if (extra < 0) bad.push_back(who + "only " + to_string(got) + " of " + it->first + " are bought, " + to_string(it->second) + " wanted");
			else if (extra >= biggest[it->first]) bad.push_back(who + "a whole pack too many of " + it->first + " is bought (" + to_string(got) + " for " + to_string(it->second) + ")");
		}
	}
	for (size_t a = 0; a < r.shown.size(); a++)
		for (size_t b = a + 1; b < r.shown.size(); b++)
			if (signature(r.shown[a]) == signature(r.shown[b])) bad.push_back("options " + to_string(a + 1) + " and " + to_string(b + 1) + " are the same cart");
	return bad;
}

// ---- the test harness ----

vector<string> notes;                              // what went wrong in the test that is running
string lastText, info;
int testsRun = 0, testsFailed = 0;

Report run(const string& json) {
	const char* tmp = getenv("TMPDIR");
	string file = string(tmp ? tmp : "/tmp") + "/medicine_cart_test_input.json";
	{
		ofstream out(file.c_str());
		out << json;
	}
	string command = "'" + programPath + "' '" + file + "' 2>&1; echo \"[exit $?]\"";
	FILE* pipe = popen(command.c_str(), "r");
	if (!pipe) {
		fprintf(stderr, "cannot start %s\n", programPath.c_str());
		exit(1);
	}
	string text;
	char buf[4096];
	size_t got;
	while ((got = fread(buf, 1, sizeof buf, pipe)) > 0) text.append(buf, got);
	pclose(pipe);
	remove(file.c_str());
	lastText = text;
	Report r;
	size_t at = text.rfind("[exit ");
	if (at == string::npos) {
		notes.push_back("the program did not finish");
		return r;
	}
	int code = atoi(text.c_str() + at + 6);
	text.resize(at);
	try {
		r = readReport(text, code);
	} catch (...) {
		notes.push_back("could not read the program's report");
		r.exitCode = code;
		return r;
	}
	vector<string> bad = problems(r);
	notes.insert(notes.end(), bad.begin(), bad.end());
	return r;
}

void test(const string& name, const function<void()>& body) {
	notes.clear();
	info.clear();
	lastText.clear();
	body();
	testsRun++;
	if (notes.empty()) {
		printf("PASS  %s%s\n", name.c_str(), info.empty() ? "" : ("  (" + info + ")").c_str());
		return;
	}
	testsFailed++;
	printf("FAIL  %s\n", name.c_str());
	for (size_t i = 0; i < notes.size(); i++) printf("        %s\n", notes[i].c_str());
	if (!lastText.empty()) {
		printf("        the program printed:\n");
		istringstream in(lastText);
		string line;
		for (int shown = 0; shown < 16 && getline(in, line); shown++) printf("          %s\n", line.c_str());
	}
}

void eq(const string& what, const string& want, const string& got) {
	if (want != got) notes.push_back(what + ": expected " + want + ", got " + got);
}

bool gotCart(const Report& r) {
	if (r.exitCode != 0) notes.push_back("expected a cart, but the program exited with " + to_string(r.exitCode));
	return r.exitCode == 0;
}

void expectTotal(const Report& r, const string& want) {
	if (gotCart(r)) eq("cheapest total", want, rupees(r.total));
}

const SiteBill* usedSite(const Report& r, const string& name) {
	const SiteBill* s = r.site(name);
	if (!s && r.exitCode == 0) notes.push_back("website " + name + " should be in the cart but is not");
	return s;
}

void expectBill(const Report& r, const string& site, const string& want) {
	if (const SiteBill* s = usedSite(r, site)) eq(site + " bill", want, rupees(s->bill));
}

void expectDiscount(const Report& r, const string& site, const string& name, const string& amount) {
	if (const SiteBill* s = usedSite(r, site)) {
		eq(site + " discount used", name, s->discountName);
		eq(site + " discount amount", amount, rupees(s->discount));
	}
}

void expectNoDiscount(const Report& r, const string& site) { expectDiscount(r, site, "", "0.00"); }

void expectDefault(const Report& r, const string& site, const string& amount) {   // the default discounts of the bill
	if (const SiteBill* s = usedSite(r, site)) eq(site + " default discount", amount, rupees(s->defaultDiscount));
}

void expectOff(const Report& r, const string& site, const string& med, ll percent, ll size = -1) {   // the "(N% off)" on the rows of a medicine, of one pack size when `size` is given
	if (const SiteBill* s = usedSite(r, site)) {
		bool seen = false;
		for (size_t i = 0; i < s->buys.size(); i++) {
			if (s->buys[i].med != med || (size >= 0 && s->buys[i].size != size)) continue;
			seen = true;
			eq(site + " " + med + " is off", to_string(percent) + "%", to_string(s->buys[i].off) + "%");
		}
		if (!seen) notes.push_back(site + " should buy " + med + (size >= 0 ? " in a pack of " + to_string(size) : string()));
	}
}

void expectUnits(const Report& r, const string& site, const string& med, ll units) {
	if (const SiteBill* s = usedSite(r, site)) {
		ll got = 0;
		for (size_t i = 0; i < s->buys.size(); i++)
			if (s->buys[i].med == med) got += s->buys[i].count * s->buys[i].size;
		eq(site + " units of " + med, to_string(units), to_string(got));
	}
}

void expectUnused(const Report& r, const string& site) {
	if (r.site(site)) notes.push_back("website " + site + " should not be in the cart");
}

void expectPick(const Report& r, size_t want, const string& med, ll qty) {   // in the first cart
	if (r.exitCode != 0 || r.shown.empty() || want > r.shown[0].picks.size()) return;
	const pair<string, ll>& p = r.shown[0].picks[want - 1];
	eq("want " + to_string(want) + " is filled with", med + " " + to_string(qty), p.first + " " + to_string(p.second));
}

void expectTied(const Report& r, ll n) {           // how many carts cost exactly the cheapest total
	if (!gotCart(r)) return;
	eq("carts at the cheapest total", to_string(n), to_string(r.tied));
	bool saysTie = r.text.find("carts cost exactly this much") != string::npos;
	if (n == 1 && saysTie) notes.push_back("a single cheapest cart is printed without a tie line");
	if (n > 1 && !saysTie) notes.push_back("tied carts need the \"carts cost exactly this much\" line");
}

void expectFee(const Report& r, const string& site, const string& name, const string& amount) {
	if (const SiteBill* s = usedSite(r, site)) {
		for (size_t i = 0; i < s->fees.size(); i++)
			if (s->fees[i].first == name) return eq(site + " fee " + name, amount, rupees(s->fees[i].second));
		notes.push_back(site + " should list the fee \"" + name + "\"");
	}
}

void expectRejected(const Report& r, const string& reason) {
	if (r.exitCode != 1) notes.push_back("expected exit 1 (bad input), the program exited with " + to_string(r.exitCode));
	if (r.text.find(reason) == string::npos) notes.push_back("the message should say \"" + reason + "\"");
}

void expectNoCart(const Report& r, const string& reason) {
	if (r.exitCode != 2) notes.push_back("expected exit 2 (no cart), the program exited with " + to_string(r.exitCode));
	if (r.text.find(reason) == string::npos) notes.push_back("the message should say \"" + reason + "\"");
}

// ---- packs and websites ----

void packTests() {
	const string oneShop = R"({"websites":[{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":20},{"size":15,"price":28}]}]}],"wants":[{"medicine":"X","quantity":)";
	test("30 tablets from packs of 10 and 15: two 15s (56.00) beat three 10s (60.00)", [oneShop] {
		expectTotal(run(oneShop + "30}]}"), "56.00");
	});
	test("25 tablets need one pack of each size (20.00 + 28.00)", [oneShop] {
		expectTotal(run(oneShop + "25}]}"), "48.00");
	});
	const string tens = R"({"websites":[{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":20}]}]}],"wants":[{"medicine":"X","quantity":)";
	test("25 tablets from packs of 10 only: three packs (30 tablets) are bought, and that is the only cart", [tens] {
		Report r = run(tens + "25}]}");
		expectTotal(r, "60.00");
		expectUnits(r, "A", "X", 30);
		if (r.exitCode == 0) eq("carts checked", "1", to_string(r.carts));
	});
	test("30 tablets from packs of 10 only: exactly three packs, buying stops once nothing is left to cover", [tens] {
		Report r = run(tens + "30}]}");
		expectTotal(r, "60.00");
		expectUnits(r, "A", "X", 30);
		if (r.exitCode == 0) eq("carts checked", "1", to_string(r.carts));
	});
	test("25 tablets from a pack of 10 (20.00) and a pack of 30 (30.00): the single 30 is cheapest", [] {
		Report r = run(R"({"websites":[{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":20},{"size":30,"price":30}]}]}],"wants":[{"medicine":"X","quantity":25}]})");
		expectTotal(r, "30.00");
		expectUnits(r, "A", "X", 30);
	});
	test("two websites together are cheaper than either alone for 25 (10 at A, 15 at B: 48.00; A alone 60.00, B alone 56.00)", [] {
		Report r = run(R"({"websites":[
			{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":20}]}]},
			{"name":"B","medicines":[{"name":"X","packs":[{"size":15,"price":28}]}]}],
			"wants":[{"medicine":"X","quantity":25}]})");
		expectTotal(r, "48.00");
		expectUnits(r, "A", "X", 10);
		expectUnits(r, "B", "X", 15);
	});
	test("the sample file's scenario (Vitamin C at SiteA, Paracetamol and Dolo at SiteB)", [] {
		Report r = run(R"({
			"websites": [
				{
					"name": "SiteA",
					"fees": [
						{ "name": "delivery", "fee": 40, "freeFrom": 500 },
						{ "name": "handling", "fee": 15, "freeFrom": 300 }
					],
					"discounts": [
						{ "name": "SAVE10", "type": "percent", "value": 10, "minOrder": 400, "maxDiscount": 100 },
						{ "name": "FLAT50", "type": "flat", "value": 50, "minOrder": 300 }
					],
					"medicines": [
						{ "name": "Paracetamol", "packs": [ { "size": 10, "price": 25 }, { "size": 15, "price": 36.5 } ], "eligibleFor": ["SAVE10", "FLAT50"] },
						{ "name": "Vitamin C", "packs": [ { "size": 30, "price": 210 } ], "eligibleFor": ["SAVE10"] },
						{ "name": "Crocin", "packs": [ { "size": 10, "price": 30 } ] }
					]
				},
				{
					"name": "SiteB",
					"fees": [ { "name": "delivery", "fee": 30, "freeFrom": 400 } ],
					"discounts": [ { "name": "NEW20", "type": "percent", "value": 20, "maxDiscount": 60 } ],
					"medicines": [
						{ "name": "Paracetamol", "packs": [ { "size": 10, "price": 15 } ], "eligibleFor": ["NEW20"] },
						{ "name": "Vitamin C", "packs": [ { "size": 30, "price": 300 } ], "eligibleFor": ["NEW20"] },
						{ "name": "Dolo", "packs": [ { "size": 15, "price": 28 } ], "eligibleFor": ["NEW20"] }
					]
				}
			],
			"wants": [
				{ "medicine": "Paracetamol", "quantity": 60 },
				{ "medicine": "Vitamin C", "quantity": 60 },
				{ "medicine": "Crocin", "quantity": 20, "alternatives": [ { "medicine": "Dolo", "quantity": 15 } ] }
			]
		})");
		expectTotal(r, "542.40");
		expectBill(r, "SiteA", "418.00");          // 2 x 210.00 - 10% (42.00) + 40.00 delivery, handling waived
		expectDiscount(r, "SiteA", "SAVE10", "42.00");
		expectBill(r, "SiteB", "124.40");          // 6 x 15.00 + 28.00 = 118.00 - 20% (23.60) + 30.00 delivery
		expectDiscount(r, "SiteB", "NEW20", "23.60");
		expectPick(r, 3, "Dolo", 15);
		expectTied(r, 1);
		if (r.exitCode == 0) eq("carts checked", "138", to_string(r.carts));   // 23 Paracetamol ways x 3 Vitamin C ways x 1 way for each of the 2 options
	});
}

// ---- fees ----

string twoShops(const string& feesA, const string& feesB) {   // A is cheap for X, B is cheap for Y
	return R"({"websites":[{"name":"A",)" + feesA +
	       R"("medicines":[{"name":"X","packs":[{"size":10,"price":20}]},{"name":"Y","packs":[{"size":10,"price":40}]}]},)" +
	       R"({"name":"B",)" + feesB +
	       R"("medicines":[{"name":"X","packs":[{"size":10,"price":40}]},{"name":"Y","packs":[{"size":10,"price":20}]}]}],)" +
	       R"("wants":[{"medicine":"X","quantity":20},{"medicine":"Y","quantity":20}]})";
}

string oneSite(const string& siteExtras, bool eligible, const string& price = "1000") {   // one medicine X, size 1, quantity 1
	return R"({"websites":[{"name":"A",)" + siteExtras +
	       R"("medicines":[{"name":"X","packs":[{"size":1,"price":)" + price + "}]" +
	       (eligible ? R"(,"eligibleFor":["D"])" : "") +
	       R"(}]}],"wants":[{"medicine":"X","quantity":1}]})";
}

struct Row { const char* name; string extras; bool eligible; const char* total; };

void feeTests() {
	test("one delivery fee beats cheaper items split over two websites", [] {
		Report r = run(twoShops(R"("fees":[{"name":"delivery","fee":100}],)", R"("fees":[{"name":"delivery","fee":120}],)"));
		expectTotal(r, "220.00");                  // all at A: 40.00 + 80.00 + 100.00; the split is 80.00 + 100.00 + 120.00
		expectUnused(r, "B");
	});
	test("splitting wins when each part reaches its own free-delivery limit exactly", [] {
		Report r = run(twoShops(R"("fees":[{"name":"delivery","fee":50,"freeFrom":40}],)", R"("fees":[{"name":"delivery","fee":50,"freeFrom":40}],)"));
		expectTotal(r, "80.00");                   // X at A is 40.00 (free), Y at B is 40.00 (free); all at one site is 120.00
		expectBill(r, "A", "40.00");
		expectBill(r, "B", "40.00");
	});
	test("a website that is not used adds no fees", [] {
		Report r = run(R"({"websites":[
			{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":20}]}]},
			{"name":"B","fees":[{"name":"delivery","fee":500}],"medicines":[{"name":"X","packs":[{"size":10,"price":30}]}]}],
			"wants":[{"medicine":"X","quantity":10}]})");
		expectTotal(r, "20.00");
		expectUnused(r, "B");
	});

	test("every fee is listed by its name, a name with a space too: one charged, one waived, one more charged", [] {
		Report r = run(oneSite(R"("fees":[{"name":"delivery","fee":40},{"name":"Packing fee","fee":25},{"name":"Service","fee":5,"freeFrom":500}],)", false));
		expectTotal(r, "1065.00");
		expectFee(r, "A", "delivery", "40.00");
		expectFee(r, "A", "Packing fee", "25.00");
		expectFee(r, "A", "Service", "0.00");
	});
	test("four fees of one website add up", [] {
		expectTotal(run(oneSite(R"("fees":[{"name":"delivery","fee":40},{"name":"handling","fee":15},{"name":"Packing","fee":25},{"name":"Service","fee":5,"freeFrom":2000}],)", false)), "1085.00");
	});
	test("two fees of one website with the same name are rejected", [] {
		expectRejected(run(oneSite(R"("fees":[{"name":"P","fee":1},{"name":"P","fee":2}],)", false)), "two fees called");
	});
	test("the old delivery and handling keys are rejected, so a fee is never dropped silently", [] {
		expectRejected(run(oneSite(R"("delivery":{"fee":40},)", false)), "unknown \"delivery\"");
		expectRejected(run(oneSite(R"("handling":{"fee":15},)", false)), "unknown \"handling\"");
	});
	test("a fee needs a name and a fee, and a typo in its keys is rejected", [] {
		expectRejected(run(oneSite(R"("fees":[{"fee":1}],)", false)), "needs \"name\"");
		expectRejected(run(oneSite(R"("fees":[{"name":"P"}],)", false)), "needs \"fee\"");
		expectRejected(run(oneSite(R"("fees":[{"name":"P","fee":1,"freefrom":5}],)", false)), "unknown \"freefrom\"");
		expectRejected(run(oneSite(R"("fees":{"name":"P","fee":1},)", false)), "must be a list");
	});
	test("an empty fees list is the same as no fees", [] {
		expectTotal(run(oneSite(R"("fees":[],)", false)), "1000.00");
	});

	Row rows[] = {
		{"delivery with no freeFrom is never waived",        R"("fees":[{"name":"delivery","fee":40}],)",                                              false, "1040.00"},
		{"a null freeFrom means the same",                    R"("fees":[{"name":"delivery","fee":40,"freeFrom":null}],)",                              false, "1040.00"},
		{"freeFrom 0 is a limit of 0: always waived",         R"("fees":[{"name":"delivery","fee":40,"freeFrom":0}],)",                                 false, "1000.00"},
		{"a cart exactly at the free-from amount is waived",  R"("fees":[{"name":"delivery","fee":40,"freeFrom":1000}],)",                              false, "1000.00"},
		{"one paisa under the free-from amount pays",         R"("fees":[{"name":"delivery","fee":40,"freeFrom":1000.01}],)",                           false, "1040.00"},
		{"handling is waived exactly at its free-from amount", R"("fees":[{"name":"handling","fee":15,"freeFrom":1000}],)",                             false, "1000.00"},
		{"handling is charged one paisa under its limit",     R"("fees":[{"name":"handling","fee":15,"freeFrom":1000.01}],)",                           false, "1015.00"},
		{"delivery and handling have separate limits",        R"("fees":[{"name":"delivery","fee":40,"freeFrom":1000},{"name":"handling","fee":15,"freeFrom":2000}],)", false, "1015.00"},
	};
	for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		Row row = rows[i];
		test(row.name, [row] { expectTotal(run(oneSite(row.extras, row.eligible)), row.total); });
	}
}

// ---- default discount and "extra" ----

string cart2(const string& siteExtras, const string& pKeys, const string& qKeys) {   // one website; P and Q cost 1000.00 each, one of each is wanted
	return R"({"websites":[{"name":"A",)" + siteExtras +
	       R"("medicines":[{"name":"P",)" + pKeys + R"("packs":[{"size":1,"price":1000}]},)" +
	       R"({"name":"Q",)" + qKeys + R"("packs":[{"size":1,"price":1000}]}]}],)" +
	       R"("wants":[{"medicine":"P","quantity":1},{"medicine":"Q","quantity":1}]})";
}

string percentD(const string& value, const string& more) {   // a percent discount called D
	return R"("discounts":[{"name":"D","type":"percent","value":)" + value + more + R"(}],)";
}

string flatD(const string& value, const string& more) {      // a flat discount called D
	return R"("discounts":[{"name":"D","type":"flat","value":)" + value + more + R"(}],)";
}

void defaultDiscountTests() {
	const string P10 = R"("defaultDiscount":10,)", P20 = R"("defaultDiscount":20,)", P40 = R"("defaultDiscount":40,)", Q20 = R"("defaultDiscount":20,)";
	const string P5 = R"("defaultDiscount":5,)", P90 = R"("defaultDiscount":90,)", D = R"("eligibleFor":["D"],)";
	const string extraT = R"(,"extra":true)", extraF = R"(,"extra":false)";

	test("each medicine takes its own default discount from its own price", [=] {
		Report r = run(cart2("", P10, Q20));
		expectTotal(r, "1700.00");
		expectDefault(r, "A", "300.00");
		expectOff(r, "A", "P", 10);
		expectOff(r, "A", "Q", 20);
	});
	test("an extra discount adds its percent to each default discount (10% + 5%, 20% + 5%)", [=] {
		Report r = run(cart2(percentD("5", extraT), P10 + D, Q20 + D));
		expectTotal(r, "1600.00");
		expectDefault(r, "A", "0.00");             // both medicines have the discount on them, so there is no default discount of its own
		expectDiscount(r, "A", "D", "400.00");     // 300.00 of default discounts and 100.00 from D, as one figure
		expectOff(r, "A", "P", 15);
		expectOff(r, "A", "Q", 25);
	});
	test("an extra left out counts as extra", [=] {
		expectTotal(run(cart2(percentD("5", ""), P10 + D, Q20 + D)), "1600.00");
	});
	test("a discount that is not extra sets every medicine to its own percent (30% on both)", [=] {
		Report r = run(cart2(percentD("30", extraF), P10 + D, Q20 + D));
		expectTotal(r, "1400.00");
		expectDefault(r, "A", "0.00");
		expectDiscount(r, "A", "D", "600.00");
		expectOff(r, "A", "P", 30);
		expectOff(r, "A", "Q", 30);
	});
	test("a discount that is not extra also replaces a default discount that is higher", [=] {
		Report a = run(cart2(percentD("30", extraF), P40 + D, D));   // 30% on both, the 40% is gone
		expectTotal(a, "1400.00");
		expectOff(a, "A", "P", 30);
		Report b = run(cart2(percentD("30", extraT), P40 + D, D));   // 70% on P and 30% on Q
		expectTotal(b, "1000.00");
		expectOff(b, "A", "P", 70);
		expectOff(b, "A", "Q", 30);
		Report r = run(cart2(percentD("30", extraF), P40 + D, ""));  // 30% on P would be worse than its 40%, so it is not used
		expectTotal(r, "1600.00");
		expectNoDiscount(r, "A");
		expectOff(r, "A", "P", 40);
	});
	test("a medicine the discount does not cover keeps its default discount", [=] {
		Report r = run(cart2(percentD("30", extraF), P10 + D, Q20));
		expectTotal(r, "1500.00");
		expectDefault(r, "A", "200.00");           // Q has no discount on it, so its default discount stands alone
		expectDiscount(r, "A", "D", "300.00");
		expectOff(r, "A", "P", 30);
		expectOff(r, "A", "Q", 20);
	});
	test("an extra discount never takes a medicine past 100% off, and Q does not use up what P cannot", [=] {
		Report r = run(cart2(percentD("20", extraT), P90 + D, D));   // P: 90% + only 10% more, Q: 20%
		expectTotal(r, "800.00");
		expectDefault(r, "A", "0.00");
		expectDiscount(r, "A", "D", "1200.00");    // P 900.00 + 100.00, Q 200.00
		expectOff(r, "A", "P", 100);
		expectOff(r, "A", "Q", 20);
	});
	test("maxDiscount limits the discount's own part, not the default discount", [=] {
		Report r = run(cart2(percentD("5", extraT + R"(,"maxDiscount":20)"), P10 + D, ""));
		expectTotal(r, "1880.00");                 // 100.00 default discount, 5% would be 50.00 but stops at 20.00
		expectDiscount(r, "A", "D", "120.00");
		if (r.text.find("(D, capped)") == string::npos) notes.push_back("a discount held back by maxDiscount should say \"capped\"");
		Report under = run(cart2(percentD("5", extraT + R"(,"maxDiscount":60)"), P10 + D, ""));
		expectTotal(under, "1850.00");             // 5% is 50.00, under the limit
		if (under.text.find("capped") != string::npos) notes.push_back("a discount under its maxDiscount should not say \"capped\"");
		expectTotal(run(cart2(percentD("30", extraF + R"(,"maxDiscount":150)"), P10 + D, D)), "1850.00");  // 30% would be 600.00 but stops at 150.00
	});
	test("minOrder counts the eligible items after their default discount", [=] {
		Report a = run(cart2(percentD("10", extraT + R"(,"minOrder":900)"), P20 + D, ""));   // P is 800.00 after its default discount
		expectTotal(a, "1800.00");
		expectNoDiscount(a, "A");
		expectOff(a, "A", "P", 20);                // no discount used: only the default discount is off
		Report b = run(cart2(percentD("10", extraT + R"(,"minOrder":800)"), P20 + D, ""));   // exactly the minimum
		expectTotal(b, "1700.00");
		expectDiscount(b, "A", "D", "300.00");     // P's 200.00 default discount and 100.00 from D
		expectOff(b, "A", "P", 30);
	});
	test("a flat discount comes off the whole cart, after the default discounts that all stay", [=] {
		Report r = run(cart2(flatD("100", ""), P5 + D, ""));       // P 1000 - 50, Q 1000, then 100 off the cart
		expectTotal(r, "1850.00");
		expectDefault(r, "A", "50.00");
		expectDiscount(r, "A", "D", "100.00");
		expectOff(r, "A", "P", 5);                 // a flat discount is not a percent of any one medicine, so its default discount stands alone
		expectOff(r, "A", "Q", 0);
		expectTotal(run(cart2(flatD("100", extraT), P5 + D, "")), "1850.00");   // extra true changes nothing
	});
	test("a flat discount needs its eligible items to reach minOrder, then it comes off the whole cart", [=] {
		expectTotal(run(cart2(flatD("100", R"(,"minOrder":900)"), D, "")), "1900.00");     // P is eligible and costs 1000.00
		Report r = run(cart2(flatD("100", R"(,"minOrder":1500)"), D, ""));                 // the cart costs 2000.00 but P alone only 1000.00
		expectTotal(r, "2000.00");
		expectNoDiscount(r, "A");
	});
	test("a flat discount is not limited to the eligible items, only to what the cart costs after the default discounts", [=] {
		expectTotal(run(cart2(flatD("1500", ""), D, "")), "500.00");           // P is the only eligible item and costs 1000.00
		Report r = run(cart2(flatD("5000", ""), P10 + D, ""));                 // the cart costs 1900.00 after P's default discount
		expectTotal(r, "0.00");
		expectDefault(r, "A", "100.00");
		expectDiscount(r, "A", "D", "1900.00");
	});
	test("a flat discount cannot be \"extra\": false because it never replaces anything", [=] {
		expectRejected(run(cart2(flatD("100", extraF), D, "")), "cannot be false on a flat discount");
	});
	test("the default discounts of a website are added up and rounded down once to the paisa", [] {
		const string X = R"({"name":"X","defaultDiscount":10,"packs":[{"size":1,"price":10.05}]})";
		const string Y = R"({"name":"Y","defaultDiscount":10,"packs":[{"size":1,"price":10.05}]})";
		const string wantsX = R"(]}],"wants":[{"medicine":"X","quantity":1})";
		expectTotal(run(R"({"websites":[{"name":"A","medicines":[)" + X + wantsX + "]}"), "9.05");   // 10% of 10.05 is 1.005, rounded down to 1.00
		expectTotal(run(R"({"websites":[{"name":"A","medicines":[)" + X + "," + Y + wantsX + R"(,{"medicine":"Y","quantity":1}]})"), "18.09");   // 2.01 together, not 1.00 + 1.00
	});
	test("a pack can have its own default discount, which wins over the medicine's", [] {
		// 10 tablets for 1000.00 (the medicine's 10%) or 5 for 600.00 (its own 50%); 15 wanted
		Report r = run(R"({"websites":[{"name":"A","medicines":[{"name":"X","defaultDiscount":10,"packs":[{"size":10,"price":1000},{"size":5,"price":600,"defaultDiscount":50}]}]}],"wants":[{"medicine":"X","quantity":15}]})");
		expectTotal(r, "900.00");                  // 3 x 5 tablets; with 10% on both packs the cheapest would be 1440.00
		expectDefault(r, "A", "900.00");
		expectOff(r, "A", "X", 50);
		// an own 0 beats the medicine's 10%: 5 tablets cost 600.00, not 540.00
		Report zero = run(R"({"websites":[{"name":"A","medicines":[{"name":"X","defaultDiscount":10,"packs":[{"size":10,"price":1000},{"size":5,"price":600,"defaultDiscount":0}]}]}],"wants":[{"medicine":"X","quantity":5}]})");
		expectTotal(zero, "600.00");
		expectOff(zero, "A", "X", 0);
	});
	test("two packs of one medicine in the cart each show their own percent", [] {
		// 15 tablets: a pack of 10 (50% off 1000.00) and a pack of 5 (20% off 500.00) cost 900.00; the cheapest other ways are 1000.00 and 1200.00
		Report r = run(R"({"websites":[{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":1000,"defaultDiscount":50},{"size":5,"price":500,"defaultDiscount":20}]}]}],"wants":[{"medicine":"X","quantity":15}]})");
		expectTotal(r, "900.00");
		expectOff(r, "A", "X", 50, 10);
		expectOff(r, "A", "X", 20, 5);
	});
	test("an extra discount adds its percent to the default discount of each pack", [=] {
		// 10 tablets: one pack of 10 (10% + 20% of 1000.00 = 700.00) or two of 5 (50% + 20% of 1200.00 = 360.00)
		Report r = run(R"({"websites":[{"name":"A",)" + percentD("20", extraT) +
		               R"("medicines":[{"name":"X","packs":[{"size":10,"price":1000,"defaultDiscount":10},{"size":5,"price":600,"defaultDiscount":50}],"eligibleFor":["D"]}]}],"wants":[{"medicine":"X","quantity":10}]})");
		expectTotal(r, "360.00");
		expectDefault(r, "A", "0.00");
		expectDiscount(r, "A", "D", "840.00");     // 600.00 of default discount and 240.00 from D
		expectOff(r, "A", "X", 70);                // the pack's own 50% and the discount's 20%
	});
	test("a percent discount is rounded down to the paisa", [] {
		expectTotal(run(oneSite(R"("discounts":[{"name":"D","type":"percent","value":10}],)", true, "10.05")), "9.05");   // 10% of 10.05 is 1.005
	});
	test("fees count the default discount like a discount: checked after it, or on the price before it", [=] {
		const string fee = R"("fees":[{"name":"delivery","fee":40,"freeFrom":1800)";
		expectTotal(run(cart2(fee + "}],", P10, Q20)), "1740.00");                                   // 1700.00 after the default discounts
		expectTotal(run(cart2(fee + R"(,"checkOn":"beforeDiscount"}],)", P10, Q20)), "1700.00");     // 2000.00 before them
	});
	test("the wallet works on the value after the default discounts", [=] {
		expectTotal(run(cart2(R"("wallet":{"percent":10,"max":500},)", P10, Q20)), "1530.00");
	});
	test("defaultDiscount must be a whole number from 0 to 100 and extra must be true or false", [=] {
		expectRejected(run(cart2("", R"("defaultDiscount":101,)", "")), "whole number from 0 to 100");
		expectRejected(run(cart2("", R"("defaultDiscount":12.5,)", "")), "whole number from 0 to 100");
		expectRejected(run(cart2("", R"("defaultDiscount":"10",)", "")), "whole number from 0 to 100");
		expectRejected(run(R"({"websites":[{"name":"A","medicines":[{"name":"X","packs":[{"size":1,"price":10,"defaultDiscount":101}]}]}],"wants":[{"medicine":"X","quantity":1}]})"), "whole number from 0 to 100");   // on a pack too
		expectRejected(run(cart2(percentD("5", R"(,"extra":"yes")"), "", "")), "must be true or false");
		expectRejected(run(cart2(percentD("5", R"(,"extra":1)"), "", "")), "must be true or false");
	});
}

// ---- which value a fee is checked on ----

void checkOnTests() {
	const string disc = R"("discounts":[{"name":"D","type":"percent","value":10}],)";   // X 1000.00 -> 900.00 after the discount
	test("a fee is checked after the discount unless the file says otherwise", [disc] {
		expectTotal(run(oneSite(R"("fees":[{"name":"delivery","fee":40,"freeFrom":1000}],)" + disc, true)), "940.00");
		expectTotal(run(oneSite(R"("fees":[{"name":"delivery","fee":40,"freeFrom":1000,"checkOn":"afterDiscount"}],)" + disc, true)), "940.00");
	});
	test("a fee set to beforeDiscount is checked on the items, before the discount", [disc] {
		expectTotal(run(oneSite(R"("fees":[{"name":"delivery","fee":40,"freeFrom":1000,"checkOn":"beforeDiscount"}],)" + disc, true)), "900.00");
	});
	test("each fee has its own checkOn", [disc] {
		Report r = run(oneSite(R"("fees":[{"name":"delivery","fee":40,"freeFrom":1000,"checkOn":"beforeDiscount"},{"name":"handling","fee":15,"freeFrom":1000}],)" + disc, true));
		expectFee(r, "A", "delivery", "0.00");
		expectFee(r, "A", "handling", "15.00");
	});
	test("checkOn must be beforeDiscount or afterDiscount", [] {
		expectRejected(run(oneSite(R"("fees":[{"name":"P","fee":1,"checkOn":"mrp"}],)", false)), "\"checkOn\" must be");
		expectRejected(run(oneSite(R"("fees":[{"name":"P","fee":1,"checkOn":5}],)", false)), "\"checkOn\" must be");
	});
}

// ---- wallet ----

void walletTests() {
	test("the wallet takes its percent of the cart value when that is below the cap", [] {
		Report r = run(oneSite(R"("wallet":{"percent":10,"max":500},)", false));
		expectTotal(r, "900.00");
		eq("A wallet", "100.00", rupees(r.site("A")->wallet));
	});
	test("the wallet never takes more than its cap", [] {
		expectTotal(run(oneSite(R"("wallet":{"percent":10,"max":50},)", false)), "950.00");
	});
	test("the wallet works on the value after the discount", [] {
		expectTotal(run(oneSite(R"("wallet":{"percent":10,"max":500},"discounts":[{"name":"D","type":"percent","value":10}],)", true)), "810.00");
	});
	test("fees are not reduced by the wallet and the wallet does not pay them", [] {
		expectTotal(run(oneSite(R"("wallet":{"percent":10,"max":500},"fees":[{"name":"delivery","fee":40}],)", false)), "940.00");
	});
	test("free-from is tested on the value after discounts, before the wallet", [] {
		expectTotal(run(oneSite(R"("wallet":{"percent":10,"max":500},"fees":[{"name":"delivery","fee":40,"freeFrom":900}],"discounts":[{"name":"D","type":"percent","value":10}],)", true)), "810.00");
	});
	test("a wallet of 0 percent or a cap of 0 takes nothing and prints no wallet line", [] {
		Report a = run(oneSite(R"("wallet":{"percent":0,"max":500},)", false));
		Report b = run(oneSite(R"("wallet":{"percent":10,"max":0},)", false));
		expectTotal(a, "1000.00");
		expectTotal(b, "1000.00");
		if (a.text.find("wallet") != string::npos || b.text.find("wallet") != string::npos) notes.push_back("no wallet line expected when nothing is taken");
	});
	test("the wallet amount is rounded down to the paisa", [] {
		expectTotal(run(oneSite(R"("wallet":{"percent":10,"max":500},)", false, "10.05")), "9.05");
	});
	test("a wallet needs a percent and a max, and a typo in its keys is rejected", [] {
		expectRejected(run(oneSite(R"("wallet":{"max":50},)", false)), "needs \"percent\"");
		expectRejected(run(oneSite(R"("wallet":{"percent":10},)", false)), "needs \"max\"");
		expectRejected(run(oneSite(R"("wallet":{"percent":10,"cap":50},)", false)), "unknown \"cap\"");
		expectRejected(run(oneSite(R"("wallet":{"percent":101,"max":50},)", false)), "whole number from 0 to 100");
		expectRejected(run(oneSite(R"("wallet":50,)", false)), "\"wallet\" must be written as");
	});
}

// ---- discounts ----

string twoDiscounts(const string& price) {
	return R"({"websites":[{"name":"A","discounts":[{"name":"PCT","type":"percent","value":10},{"name":"FLAT","type":"flat","value":15}],)"
	       R"("medicines":[{"name":"X","packs":[{"size":1,"price":)" + price + R"(}],"eligibleFor":["PCT","FLAT"]}]}],"wants":[{"medicine":"X","quantity":1}]})";
}

string limitShop(const string& discounts, const string& eligible) {   // X costs 500.00; delivery 100.00, free from 450.00
	return R"({"websites":[{"name":"A","fees":[{"name":"delivery","fee":100,"freeFrom":450}],"discounts":[)" + discounts +
	       R"(],"medicines":[{"name":"X","packs":[{"size":1,"price":500}],"eligibleFor":[)" + eligible +
	       R"(]}]}],"wants":[{"medicine":"X","quantity":1}]})";
}

void discountTests() {
	Row rows[] = {
		{"percent discount with no cap",                     R"("discounts":[{"name":"D","type":"percent","value":10}],)",                                 true, "900.00"},
		{"percent discount stops at maxDiscount",             R"("discounts":[{"name":"D","type":"percent","value":10,"maxDiscount":30}],)",                true, "970.00"},
		{"maxDiscount 0 is a cap of 0, not 'no cap'",         R"("discounts":[{"name":"D","type":"percent","value":10,"maxDiscount":0}],)",                 true, "1000.00"},
		{"a null maxDiscount means no cap",                   R"("discounts":[{"name":"D","type":"percent","value":10,"maxDiscount":null}],)",              true, "900.00"},
		{"flat discount",                                     R"("discounts":[{"name":"D","type":"flat","value":50}],)",                                    true, "950.00"},
		{"maxDiscount also limits a flat discount",           R"("discounts":[{"name":"D","type":"flat","value":50,"maxDiscount":30}],)",                   true, "970.00"},
		{"eligible items exactly at minOrder qualify",        R"("discounts":[{"name":"D","type":"percent","value":10,"minOrder":1000}],)",                 true, "900.00"},
		{"eligible items one paisa under minOrder do not",    R"("discounts":[{"name":"D","type":"percent","value":10,"minOrder":1000.01}],)",              true, "1000.00"},
		{"fees are checked after the discount",               R"("discounts":[{"name":"D","type":"percent","value":10}],"fees":[{"name":"delivery","fee":40,"freeFrom":1000}],)", true, "940.00"},
	};
	for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
		Row row = rows[i];
		test(row.name, [row] { expectTotal(run(oneSite(row.extras, row.eligible)), row.total); });
	}

	const string shop = R"({"websites":[{"name":"A","discounts":[{"name":"D","type":"percent","value":10,"minOrder":100}],"medicines":[)"
	                    R"({"name":"X","packs":[{"size":1,"price":60}],"eligibleFor":["D"]},{"name":"N","packs":[{"size":1,"price":80}]},)"
	                    R"({"name":"Y","packs":[{"size":1,"price":60}],"eligibleFor":["D"]}]}],"wants":[)";
	test("minimum order counts only the eligible items (60.00 eligible + 80.00 not)", [shop] {
		Report r = run(shop + R"({"medicine":"X","quantity":1},{"medicine":"N","quantity":1}]})");
		expectTotal(r, "140.00");
		expectNoDiscount(r, "A");
	});
	test("percent is taken from the eligible items only (10% of 120.00, not of 200.00)", [shop] {
		Report r = run(shop + R"({"medicine":"X","quantity":2},{"medicine":"N","quantity":1}]})");
		expectTotal(r, "188.00");
		expectDiscount(r, "A", "D", "12.00");
	});
	test("eligible items of different medicines add up to the minimum order", [shop] {
		Report r = run(shop + R"({"medicine":"X","quantity":1},{"medicine":"Y","quantity":1}]})");
		expectTotal(r, "108.00");
		expectDiscount(r, "A", "D", "12.00");
	});
	test("a flat discount comes off the whole cart, never more than the cart costs (500.00 off 300.00 of which 200.00 is eligible)", [] {
		Report r = run(R"({"websites":[{"name":"A","discounts":[{"name":"D","type":"flat","value":500}],"medicines":[
			{"name":"X","packs":[{"size":1,"price":200}],"eligibleFor":["D"]},{"name":"N","packs":[{"size":1,"price":100}]}]}],
			"wants":[{"medicine":"X","quantity":1},{"medicine":"N","quantity":1}]})");
		expectTotal(r, "0.00");
		expectDiscount(r, "A", "D", "300.00");
	});
	test("one discount per website, no stacking: flat 15.00 beats 10% of 100.00", [] {
		Report r = run(twoDiscounts("100"));
		expectTotal(r, "85.00");
		expectDiscount(r, "A", "FLAT", "15.00");
	});
	test("one discount per website, no stacking: 10% of 200.00 beats flat 15.00", [] {
		Report r = run(twoDiscounts("200"));
		expectTotal(r, "180.00");
		expectDiscount(r, "A", "PCT", "20.00");
	});
	test("a smaller discount wins when the bigger one drops the cart under the free-delivery limit", [] {
		Report r = run(limitShop(R"({"name":"BIG","type":"flat","value":60},{"name":"SMALL","type":"percent","value":10})", R"("BIG","SMALL")"));
		expectTotal(r, "450.00");                  // SMALL: 450.00 is free delivery; BIG: 440.00 + 100.00; none: 500.00
		expectDiscount(r, "A", "SMALL", "50.00");
	});
	test("no discount at all is used when it would make the cart dearer once fees are counted", [] {
		Report r = run(limitShop(R"({"name":"BIG","type":"flat","value":60})", R"("BIG")"));
		expectTotal(r, "500.00");                  // with the discount: 440.00 + 100.00 delivery
		expectNoDiscount(r, "A");
	});
}

// ---- alternatives ----

void choiceTests() {
	test("a cheaper alternative is chosen", [] {
		Report r = run(R"({"websites":[{"name":"A","medicines":[{"name":"P","packs":[{"size":10,"price":30}]},{"name":"D","packs":[{"size":10,"price":25}]}]}],
			"wants":[{"medicine":"P","quantity":10,"alternatives":[{"medicine":"D","quantity":10}]}]})");
		expectTotal(r, "25.00");
		expectPick(r, 1, "D", 10);
	});
	test("the alternative loses when its website's delivery fee makes it dearer (30.00 vs 25.00 + 40.00)", [] {
		Report r = run(R"({"websites":[
			{"name":"A","medicines":[{"name":"P","packs":[{"size":10,"price":30}]}]},
			{"name":"B","fees":[{"name":"delivery","fee":40}],"medicines":[{"name":"D","packs":[{"size":10,"price":25}]}]}],
			"wants":[{"medicine":"P","quantity":10,"alternatives":[{"medicine":"D","quantity":10}]}]})");
		expectTotal(r, "30.00");
		expectPick(r, 1, "P", 10);
	});
	test("the alternative is bought when nobody sells the wanted medicine", [] {
		Report r = run(R"({"websites":[{"name":"A","medicines":[{"name":"D","packs":[{"size":10,"price":25}]}]}],
			"wants":[{"medicine":"P","quantity":10,"alternatives":[{"medicine":"D","quantity":10}]}]})");
		expectTotal(r, "25.00");
		expectPick(r, 1, "D", 10);
	});
}

// ---- tied carts ----

string identicalShops(int n) {                     // n websites that all sell X in a pack of 10 for 20.00; 10 of X wanted
	string j = R"({"websites":[)";
	for (int i = 0; i < n; i++)
		j += string(i ? "," : "") + R"({"name":"S)" + to_string(i) + R"(","medicines":[{"name":"X","packs":[{"size":10,"price":20}]}]})";
	return j + R"(],"wants":[{"medicine":"X","quantity":10}]})";
}

void tieTests() {
	test("two websites with the same price: both carts are listed", [] {
		Report r = run(R"({"websites":[
			{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":20}]}]},
			{"name":"B","medicines":[{"name":"X","packs":[{"size":10,"price":20}]}]}],
			"wants":[{"medicine":"X","quantity":10}]})");
		expectTotal(r, "20.00");
		expectTied(r, 2);
		if (r.shown.size() == 2) {
			bool a0 = r.shown[0].site("A") != nullptr, b0 = r.shown[0].site("B") != nullptr;
			bool a1 = r.shown[1].site("A") != nullptr, b1 = r.shown[1].site("B") != nullptr;
			if (a0 == b0 || a1 == b1 || a0 == a1) notes.push_back("one option should buy at A only and the other at B only");
		}
	});
	test("an alternative at the same price is listed as a second option", [] {
		Report r = run(R"({"websites":[{"name":"A","medicines":[{"name":"P","packs":[{"size":10,"price":25}]},{"name":"D","packs":[{"size":10,"price":25}]}]}],
			"wants":[{"medicine":"P","quantity":10,"alternatives":[{"medicine":"D","quantity":10}]}]})");
		expectTotal(r, "25.00");
		expectTied(r, 2);
		if (r.shown.size() == 2 && r.shown[0].picks.size() == 1 && r.shown[1].picks.size() == 1) {
			string x = r.shown[0].picks[0].first, y = r.shown[1].picks[0].first;
			if (!((x == "P" && y == "D") || (x == "D" && y == "P"))) notes.push_back("one option should buy P and the other D, got " + x + " and " + y);
		}
	});
	test("a dearer cart found earlier is dropped once a cheaper one turns up, whichever website comes first", [] {
		for (int dearFirst = 0; dearFirst < 2; dearFirst++) {
			Report r = run(string(R"({"websites":[{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":)") + (dearFirst ? "25" : "20") + R"(}]}]},
				{"name":"B","medicines":[{"name":"X","packs":[{"size":10,"price":)" + (dearFirst ? "20" : "25") + R"(}]}]}],
				"wants":[{"medicine":"X","quantity":10}]})");
			expectTotal(r, "20.00");
			expectTied(r, 1);
			expectUnused(r, dearFirst ? "A" : "B");
		}
	});
	test("10 tied carts: all 10 are shown and nothing is said about leaving some out", [] {
		Report r = run(identicalShops(10));
		expectTied(r, 10);
		if (r.text.find("showing") != string::npos) notes.push_back("all 10 are shown, so the report should not say \"showing\"");
	});
	test("11 tied carts: 10 are shown, all 11 are counted, and the report says so", [] {
		Report r = run(identicalShops(11));
		expectTied(r, 11);
		if (r.text.find("11 carts cost exactly this much; showing 10 of them") == string::npos) notes.push_back("the report should say \"11 carts cost exactly this much; showing 10 of them\"");
	});
}

// ---- no cart possible ----

void noCartTests() {
	const string shop = R"({"websites":[{"name":"A","medicines":[{"name":"X","packs":[{"size":10,"price":20}]}]}],"wants":[)";
	test("nobody sells the medicine: no cart, and the message says so", [shop] {
		expectNoCart(run(shop + R"({"medicine":"Z","quantity":10}]})"), "no website sells it");
	});
	test("only the want that cannot be filled is named", [shop] {
		Report r = run(shop + R"({"medicine":"X","quantity":10},{"medicine":"Y","quantity":5}]})");
		expectNoCart(r, "Want 2 cannot be filled");
		if (r.text.find("Want 1") != string::npos) notes.push_back("Want 1 can be filled and should not be named");
	});
}

// ---- an independent search to compare the program with ----

struct MPack { ll size, price, defaultDiscount; };             // defaultDiscount: -1 left out of the file (then the medicine's counts)
struct MListing { string med; vector<MPack> packs; vector<int> eligible; ll defaultDiscount; MListing() : defaultDiscount(-1) {} };   // defaultDiscount: -1 left out of the file
struct MDiscount { bool percent; ll value, minOrder, cap; int extra; };   // minOrder, cap: -1 left out of the file, -2 written as null; extra: -1 left out (counts as true), 0 false, 1 true
struct MFee { ll fee, freeFrom; int checkOn; };                // freeFrom: -1 left out of the file, -2 written as null; checkOn: 0 left out, 1 "afterDiscount", 2 "beforeDiscount"
struct MWallet { ll percent, max; };                           // max -1: the website has no wallet
struct MSite { string name; MWallet wallet; vector<MFee> fees; vector<MDiscount> discounts; vector<MListing> listings; MSite() { wallet.percent = 0; wallet.max = -1; } };
struct MWant { vector<pair<string, ll> > options; };           // the wanted medicine first, then its alternatives
struct Instance { vector<MSite> sites; vector<MWant> wants; };
struct Slot { int site, listing, pack; ll size, price; };      // one pack size of a medicine on sale

string limitJson(ll v) { return v == -2 ? string("null") : rupees(v); }

string toJson(const Instance& in) {
	string j = "{\"websites\":[";
	for (size_t i = 0; i < in.sites.size(); i++) {
		const MSite& s = in.sites[i];
		j += string(i ? "," : "") + "{\"name\":\"" + s.name + "\",";
		if (s.wallet.max >= 0) j += "\"wallet\":{\"percent\":" + to_string(s.wallet.percent) + ",\"max\":" + rupees(s.wallet.max) + "},";
		if (!s.fees.empty()) {
			j += "\"fees\":[";
			for (size_t e = 0; e < s.fees.size(); e++) {
				const MFee& f = s.fees[e];
				j += string(e ? "," : "") + "{\"name\":\"F" + to_string(e) + "\",\"fee\":" + rupees(f.fee);
				if (f.freeFrom != -1) j += ",\"freeFrom\":" + limitJson(f.freeFrom);
				if (f.checkOn) j += string(",\"checkOn\":\"") + (f.checkOn == 2 ? "beforeDiscount" : "afterDiscount") + "\"";
				j += "}";
			}
			j += "],";
		}
		if (!s.discounts.empty()) {
			j += "\"discounts\":[";
			for (size_t d = 0; d < s.discounts.size(); d++) {
				const MDiscount& D = s.discounts[d];
				j += string(d ? "," : "") + "{\"name\":\"D" + to_string(d) + "\",\"type\":\"" + (D.percent ? "percent" : "flat") +
				     "\",\"value\":" + (D.percent ? to_string(D.value) : rupees(D.value));
				if (D.extra != -1) j += string(",\"extra\":") + (D.extra ? "true" : "false");
				if (D.minOrder != -1) j += ",\"minOrder\":" + limitJson(D.minOrder);
				if (D.cap != -1) j += ",\"maxDiscount\":" + limitJson(D.cap);
				j += "}";
			}
			j += "],";
		}
		j += "\"medicines\":[";
		for (size_t l = 0; l < s.listings.size(); l++) {
			const MListing& L = s.listings[l];
			j += string(l ? "," : "") + "{\"name\":\"" + L.med + "\",";
			if (L.defaultDiscount != -1) j += "\"defaultDiscount\":" + to_string(L.defaultDiscount) + ",";
			j += "\"packs\":[";
			for (size_t p = 0; p < L.packs.size(); p++) {
				j += string(p ? "," : "") + "{\"size\":" + to_string(L.packs[p].size) + ",\"price\":" + rupees(L.packs[p].price);
				if (L.packs[p].defaultDiscount != -1) j += ",\"defaultDiscount\":" + to_string(L.packs[p].defaultDiscount);
				j += "}";
			}
			j += "]";
			if (!L.eligible.empty()) {
				j += ",\"eligibleFor\":[";
				for (size_t e = 0; e < L.eligible.size(); e++) j += string(e ? "," : "") + "\"D" + to_string(L.eligible[e]) + "\"";
				j += "]";
			}
			j += "}";
		}
		j += "]}";
	}
	j += "],\"wants\":[";
	for (size_t w = 0; w < in.wants.size(); w++) {
		const vector<pair<string, ll> >& o = in.wants[w].options;
		j += string(w ? "," : "") + "{\"medicine\":\"" + o[0].first + "\",\"quantity\":" + to_string(o[0].second);
		if (o.size() > 1) {
			j += ",\"alternatives\":[";
			for (size_t k = 1; k < o.size(); k++)
				j += string(k > 1 ? "," : "") + "{\"medicine\":\"" + o[k].first + "\",\"quantity\":" + to_string(o[k].second) + "}";
			j += "]";
		}
		j += "}";
	}
	return j + "]}";
}

// The default discount of a pack: its own when the file gives one, else the medicine's, else none.
ll defaultOf(const MListing& L, const MPack& P) {
	return P.defaultDiscount >= 0 ? P.defaultDiscount : max(0LL, L.defaultDiscount);
}

// Does the percent discount number d of the website apply to this medicine? (A flat one is off the whole cart, not a percent of a medicine.)
bool coversMedicine(const MSite& s, const MListing& L, int d) {
	return d >= 0 && s.discounts[d].percent && find(L.eligible.begin(), L.eligible.end(), d) != L.eligible.end();
}

// The percent off a pack in all: its default discount, with the discount used (number d, when it covers the medicine) added to it or put in its place.
ll offOf(const MListing& L, const MPack& P, const MSite& s, int d) {
	ll def = defaultOf(L, P);
	if (!coversMedicine(s, L, d)) return def;
	const MDiscount& D = s.discounts[d];
	return D.extra == 0 ? D.value : def + min(D.value, 100 - def);   // an extra discount never takes a pack past 100% off
}

// The cheapest bill of one website for what is bought there (money per listing and pack, in paise).
ll siteBill(const MSite& s, const vector<vector<ll> >& money) {
	ll items = 0;
	for (size_t l = 0; l < money.size(); l++)
		for (size_t p = 0; p < money[l].size(); p++) items += money[l][p];
	if (items == 0) return 0;
	ll best = -1;
	for (int d = -1; d < (int)s.discounts.size(); d++) {
		const MDiscount* D = d >= 0 ? &s.discounts[d] : nullptr;
		bool replaces = D && D->percent && D->extra == 0;
		ll keptW = 0, eligMoney = 0, eligDefW = 0, couponW = 0;   // money x percent, added up over the packs
		for (size_t l = 0; l < money.size(); l++) {
			const MListing& L = s.listings[l];
			bool covered = D && find(L.eligible.begin(), L.eligible.end(), d) != L.eligible.end();
			for (size_t p = 0; p < money[l].size(); p++) {
				ll m = money[l][p], def = defaultOf(L, L.packs[p]);
				keptW += m * (covered && replaces ? 0 : def);   // a replacing discount takes the default discount of its items away
				if (!covered) continue;
				eligMoney += m;
				eligDefW += m * def;
				if (D->percent) couponW += m * (replaces ? D->value : min(D->value, 100 - def));   // extra: a pack never goes past 100% off
			}
		}
		ll discount = 0;
		if (D) {
			if (D->minOrder >= 0 && eligMoney - eligDefW / 100 < D->minOrder) continue;
			discount = D->percent ? couponW / 100 : D->value;
			if (D->cap >= 0) discount = min(discount, D->cap);
			if (!D->percent) discount = min(discount, items - keptW / 100);   // flat: comes off the whole cart
		}
		ll net = items - keptW / 100 - discount, fees = 0, wallet = s.wallet.max < 0 ? 0 : min(net * s.wallet.percent / 100, s.wallet.max);
		for (size_t e = 0; e < s.fees.size(); e++)
			if (!(s.fees[e].freeFrom >= 0 && (s.fees[e].checkOn == 2 ? items : net) >= s.fees[e].freeFrom)) fees += s.fees[e].fee;
		if (best < 0 || net - wallet + fees < best) best = net - wallet + fees;
	}
	return best;
}

vector<Slot> slotsOf(const Instance& in, const string& med) {
	vector<Slot> out;
	for (size_t s = 0; s < in.sites.size(); s++)
		for (size_t l = 0; l < in.sites[s].listings.size(); l++) {
			const MListing& L = in.sites[s].listings[l];
			if (L.med != med) continue;
			for (size_t p = 0; p < L.packs.size(); p++) {
				Slot slot = {(int)s, (int)l, (int)p, L.packs[p].size, L.packs[p].price};
				out.push_back(slot);
			}
		}
	return out;
}

// every combination of options, as the (medicine, quantity) to buy for each want
vector<vector<pair<string, ll> > > allNeeds(const Instance& in) {
	vector<vector<pair<string, ll> > > out;
	vector<size_t> pick(in.wants.size(), 0);
	while (true) {
		vector<pair<string, ll> > need;
		for (size_t w = 0; w < pick.size(); w++) need.push_back(in.wants[w].options[pick[w]]);
		out.push_back(need);
		size_t w = 0;
		while (w < pick.size() && ++pick[w] == in.wants[w].options.size()) pick[w++] = 0;
		if (w == pick.size()) break;
	}
	return out;
}

// How many ways there are to buy `need` or more. The pack types are taken in order and the buying stops as soon as the
// packs cover `need`, so the last type used holds no pack more than needed (25 from packs of 10: 3 packs, not 4).
ll coverCount(const vector<Slot>& slots, ll need) {
	vector<ll> before(need, 0);                    // before[p]: mixes of the earlier pack types that add up to exactly p (p < need)
	before[0] = 1;
	ll count = 0;
	for (size_t j = 0; j < slots.size(); j++) {
		for (ll p = 0; p < need; p++) count += before[p];   // type j is the last one used, how many it takes is fixed by p
		for (ll v = slots[j].size; v < need; v++) before[v] += before[v - slots[j].size];
	}
	return count;
}

ll expectedCarts(const Instance& in) {
	ll carts = 0;
	vector<vector<pair<string, ll> > > needs = allNeeds(in);
	for (size_t n = 0; n < needs.size(); n++) {
		ll product = 1;
		for (vector<pair<string, ll> >::const_iterator it = needs[n].begin(); it != needs[n].end(); ++it)
			product *= coverCount(slotsOf(in, it->first), it->second);
		carts += product;
	}
	return carts;
}

void waysToBuy(const vector<Slot>& slots, size_t i, ll left, vector<ll>& counts, vector<vector<ll> >& found) {
	if (i == slots.size()) {
		if (left == 0) found.push_back(counts);
		return;
	}
	for (ll n = 0; n * slots[i].size <= left; n++) {
		counts[i] = n;
		waysToBuy(slots, i + 1, left - n * slots[i].size, counts, found);
	}
	counts[i] = 0;
}

// The same ways, listed: every exact mix for a total from `need` up to one biggest pack over, kept when the last pack type
// used has no pack more than needed (taking one of its packs away would no longer cover `need`).
void coverWays(const vector<Slot>& slots, ll need, vector<vector<ll> >& found) {
	ll biggest = 0;
	for (size_t i = 0; i < slots.size(); i++) biggest = max(biggest, slots[i].size);
	for (ll total = need; total < need + biggest; total++) {
		vector<vector<ll> > exact;
		vector<ll> counts(slots.size(), 0);
		waysToBuy(slots, 0, total, counts, exact);
		for (size_t w = 0; w < exact.size(); w++) {
			size_t last = 0;
			for (size_t i = 0; i < slots.size(); i++)
				if (exact[w][i] > 0) last = i;
			if (total - slots[last].size < need) found.push_back(exact[w]);
		}
	}
}

ll cheapest(const Instance& in, ll* cartsOut, ll* tiesOut) {      // -1 when no cart exists; ties: carts at the cheapest total
	ll best = -1, carts = 0, ties = 0;
	vector<vector<pair<string, ll> > > needs = allNeeds(in);
	for (size_t n = 0; n < needs.size(); n++) {
		vector<vector<Slot> > slots;
		vector<vector<vector<ll> > > options;        // per medicine: every way to buy it
		bool possible = true;
		for (vector<pair<string, ll> >::const_iterator it = needs[n].begin(); it != needs[n].end(); ++it) {
			slots.push_back(slotsOf(in, it->first));
			vector<vector<ll> > found;
			coverWays(slots.back(), it->second, found);
			if (found.empty()) possible = false;
			options.push_back(found);
		}
		if (!possible) continue;
		vector<size_t> at(options.size(), 0);
		while (true) {
			vector<vector<vector<ll> > > money(in.sites.size());   // per website, per listing, per pack
			for (size_t s = 0; s < in.sites.size(); s++) {
				money[s].resize(in.sites[s].listings.size());
				for (size_t l = 0; l < money[s].size(); l++) money[s][l].assign(in.sites[s].listings[l].packs.size(), 0);
			}
			for (size_t m = 0; m < options.size(); m++)
				for (size_t j = 0; j < slots[m].size(); j++)
					money[slots[m][j].site][slots[m][j].listing][slots[m][j].pack] += options[m][at[m]][j] * slots[m][j].price;
			ll total = 0;
			for (size_t s = 0; s < in.sites.size(); s++) total += siteBill(in.sites[s], money[s]);
			carts++;
			if (best < 0 || total < best) {
				best = total;
				ties = 1;
			}
			else if (total == best) ties++;
			size_t k = 0;
			while (k < at.size() && ++at[k] == options[k].size()) at[k++] = 0;
			if (k == at.size()) break;
		}
	}
	if (cartsOut) *cartsOut = carts;
	if (tiesOut) *tiesOut = ties;
	return best;
}

// The printed cart must be made of real packs, fill each want with one of its options,
// and each printed bill must be the cheapest bill for what that website sells in the cart.
void agreesWithModel(const Instance& in, const string& who, const Cart& cart) {
	if (cart.picks.size() != in.wants.size()) {
		notes.push_back(who + "the report lists " + to_string(cart.picks.size()) + " wants, expected " + to_string(in.wants.size()));
		return;
	}
	for (size_t w = 0; w < in.wants.size(); w++) {
		const vector<pair<string, ll> >& o = in.wants[w].options;
		if (find(o.begin(), o.end(), cart.picks[w]) == o.end())
			notes.push_back(who + "want " + to_string(w + 1) + " is filled with " + cart.picks[w].first + " " + to_string(cart.picks[w].second) + ", which is not one of its options");
	}
	for (size_t i = 0; i < cart.sites.size(); i++) {
		const SiteBill& sb = cart.sites[i];
		const MSite* site = nullptr;
		for (size_t s = 0; s < in.sites.size(); s++)
			if (in.sites[s].name == sb.name) site = &in.sites[s];
		if (!site) {
			notes.push_back(who + "the report names a website that does not exist: " + sb.name);
			continue;
		}
		vector<vector<ll> > money(site->listings.size());
		for (size_t l = 0; l < money.size(); l++) money[l].assign(site->listings[l].packs.size(), 0);
		int used = sb.discountName.empty() ? -1 : atoi(sb.discountName.c_str() + 1);   // the discount the report used, named D0, D1 ...
		for (size_t k = 0; k < sb.buys.size(); k++) {
			const Buy& b = sb.buys[k];
			bool found = false;
			for (size_t l = 0; l < site->listings.size(); l++) {
				if (site->listings[l].med != b.med) continue;
				for (size_t p = 0; p < site->listings[l].packs.size(); p++) {
					const MPack& pk = site->listings[l].packs[p];
					if (pk.size == b.size && pk.price == b.price) {
						found = true;
						money[l][p] += b.amount;
						ll off = offOf(site->listings[l], pk, *site, used);
						if (b.off != off) notes.push_back(who + sb.name + ": " + b.med + " (pack of " + to_string(b.size) + ") says " + to_string(b.off) + "% off, expected " + to_string(off) + "%");
					}
				}
			}
			if (!found) notes.push_back(who + sb.name + " is shown buying " + b.med + " in a pack it does not sell");
		}
		ll aloneW = 0;                                 // money x default percent, of the items the discount used does not cover
		for (size_t l = 0; l < money.size(); l++)
			for (size_t p = 0; p < money[l].size(); p++)
				if (!coversMedicine(*site, site->listings[l], used)) aloneW += money[l][p] * defaultOf(site->listings[l], site->listings[l].packs[p]);
		if (aloneW / 100 != sb.defaultDiscount)        // a default discount is only shown on its own for items with no discount on them
			notes.push_back(who + sb.name + ": the default discount line is " + rupees(sb.defaultDiscount) + " but the items with no discount on them have " + rupees(aloneW / 100));
		ll cheapestBill = siteBill(*site, money);
		if (cheapestBill != sb.bill)
			notes.push_back(who + sb.name + ": the bill is " + rupees(sb.bill) + " but the cheapest bill for what it sells here is " + rupees(cheapestBill));
	}
}

// ---- random instances ----

ll randomLimit(mt19937& g, int lo, int hi, int step) {   // paise, or -1 (left out) or -2 (null)
	unsigned roll = g() % 6;
	if (roll < 2) return -1;
	if (roll < 3) return -2;
	return 100LL * (lo + step * (int)(g() % (unsigned)((hi - lo) / step + 1)));
}

MFee randomFee(mt19937& g) {
	MFee f;
	f.fee = 100LL * (10 + 5 * (int)(g() % 11));
	f.freeFrom = randomLimit(g, 30, 200, 10);
	f.checkOn = g() % 3;
	return f;
}

void addListing(MSite& site, int med, mt19937& g) {
	static const int sizes[] = {1, 2, 3, 5, 10};
	MListing l;
	l.med = "M" + to_string(med);
	static const int defaults[] = {-1, -1, 0, 5, 10, 15, 20, 30, 50, 80, 100};   // -1: left out of the file
	int first = g() % 5, second = g() % 5;
	MPack a = {sizes[first], 100LL * (5 + (int)(g() % 116)), defaults[g() % 11]};
	l.packs.push_back(a);
	if (second != first && g() % 2) {
		MPack b = {sizes[second], 100LL * (5 + (int)(g() % 116)), defaults[g() % 11]};
		l.packs.push_back(b);
	}
	for (size_t d = 0; d < site.discounts.size(); d++)
		if (g() % 2) l.eligible.push_back((int)d);
	l.defaultDiscount = defaults[g() % 11];
	site.listings.push_back(l);
}

Instance makeInstance(mt19937& g) {
	Instance in;
	int sites = 1 + g() % 3, meds = 3 + g() % 4;
	for (int s = 0; s < sites; s++) {
		MSite site;
		site.name = "S" + to_string(s);
		for (int e = g() % 4; e > 0; e--) site.fees.push_back(randomFee(g));   // 0 to 3 fees
		if (g() % 2) {                             // half of the websites have a wallet
			site.wallet.percent = 5 * (int)(g() % 21);
			site.wallet.max = 100LL * 10 * (int)(g() % 21);
		}
		int discounts = g() % 3;
		for (int d = 0; d < discounts; d++) {
			MDiscount D;
			D.percent = g() % 2 == 0;
			D.value = D.percent ? 5 + 5 * (int)(g() % 8) : 100LL * (5 + 5 * (int)(g() % 8));
			D.minOrder = randomLimit(g, 0, 150, 10);
			D.cap = randomLimit(g, 0, 40, 5);
			D.extra = D.percent ? (int)(g() % 3) - 1 : (g() % 2 ? 1 : -1);   // left out, false or true (a flat one cannot be false)
			site.discounts.push_back(D);
		}
		in.sites.push_back(site);
	}
	for (int m = 0; m < meds; m++) {
		bool sold = false;
		for (int s = 0; s < sites; s++)
			if (g() % 5 < 3) {
				addListing(in.sites[s], m, g);
				sold = true;
			}
		if (!sold && g() % 2) addListing(in.sites[g() % sites], m, g);   // half of the unsold ones stay unsold, so some wants have no cart
	}
	for (int s = 0; s < sites; s++)
		if (in.sites[s].listings.empty()) addListing(in.sites[s], g() % meds, g);
	if (sites > 1 && g() % 3 == 0) {               // a twin of the first website, so that carts tie
		string name = in.sites[sites - 1].name;
		in.sites[sites - 1] = in.sites[0];
		in.sites[sites - 1].name = name;
	}
	vector<int> unused;                            // the wants list names each medicine once
	for (int m = 0; m < meds; m++) unused.push_back(m);
	int wants = min(1 + (int)(g() % 3), meds);
	in.wants.resize(wants);
	for (int pass = 0; pass < 3; pass++)           // pass 0 picks the wanted medicines, the next two may add alternatives
		for (int w = 0; w < wants && !unused.empty(); w++) {
			if (pass > 0 && g() % 2) continue;
			size_t at = g() % unused.size();
			in.wants[w].options.push_back(make_pair("M" + to_string(unused[at]), (ll)(1 + g() % 9)));
			unused.erase(unused.begin() + at);
		}
	return in;
}

void searchTests() {
	test("every way to cover 40 tablets with the packs of 1, 5 and 10 of 3 websites is tried exactly once", [] {
		Instance in;
		for (int s = 0; s < 3; s++) {
			MSite site;
			site.name = "S" + to_string(s);
			MListing l;
			l.med = "X";
			MPack a = {1, 100 + 10 * s, -1}, b = {5, 450 - 20 * s, -1}, c = {10, 800 + 30 * s, -1};
			l.packs.push_back(a);
			l.packs.push_back(b);
			l.packs.push_back(c);
			site.listings.push_back(l);
			in.sites.push_back(site);
		}
		MWant w;
		w.options.push_back(make_pair(string("X"), 40LL));
		in.wants.push_back(w);
		Report r = run(toJson(in));
		if (!gotCart(r)) return;
		eq("carts checked", to_string(expectedCarts(in)), to_string(r.carts));
		eq("cheapest total", rupees(cheapest(in, nullptr, nullptr)), rupees(r.total));
	});

	test("random instances: same cheapest total as the independent search, a valid cart, every way to cover tried once", [] {
		mt19937 g(20261213);
		int accepted = 0, withCart = 0, withTies = 0, failing = 0;
		vector<string> report;
		for (int tried = 0; accepted < 250 && tried < 20000; tried++) {
			Instance in = makeInstance(g);
			ll expected = expectedCarts(in);
			if (expected > 20000) continue;        // keeps every run quick
			accepted++;
			notes.clear();
			string json = toJson(in);
			Report r = run(json);
			ll carts = 0, ties = 0, best = cheapest(in, &carts, &ties);
			if (carts != expected) notes.push_back("TEST BUG: the independent search counted " + to_string(carts) + " carts, the formula " + to_string(expected));
			if (best < 0) {
				if (r.exitCode != 2) notes.push_back("no cart exists, but the program exited with " + to_string(r.exitCode));
			} else {
				withCart++;
				if (r.exitCode != 0) notes.push_back("a cart costing " + rupees(best) + " exists, but the program exited with " + to_string(r.exitCode));
				else {
					if (r.total != best) notes.push_back("cheapest total: expected " + rupees(best) + ", got " + rupees(r.total));
					if (r.carts != expected) notes.push_back("carts checked: expected " + to_string(expected) + ", got " + to_string(r.carts));
					if (r.tied != ties) notes.push_back("carts at the cheapest total: expected " + to_string(ties) + ", got " + to_string(r.tied));
					for (size_t i = 0; i < r.shown.size(); i++)
						agreesWithModel(in, r.shown.size() > 1 ? "option " + to_string(i + 1) + ": " : "", r.shown[i]);
					if (ties > 1) withTies++;
				}
			}
			if (notes.empty()) continue;
			failing++;
			if (failing > 3) continue;
			for (size_t i = 0; i < notes.size(); i++) report.push_back("instance " + to_string(accepted) + ": " + notes[i]);
			report.push_back("input: " + json);
		}
		if (failing > 3) report.push_back(to_string(failing) + " instances disagreed in all");
		info = to_string(accepted) + " instances, " + to_string(withCart) + " with a cart (" + to_string(withTies) + " with tied carts), " + to_string(accepted - withCart) + " without";
		notes = report;
	});
}

int main(int argc, char** argv) {
	if (argc > 1) programPath = argv[1];
	if (run("").exitCode != 1) {
		fprintf(stderr, "cannot run %s: build it first, or give its path as the argument\n", programPath.c_str());
		return 2;
	}
	packTests();
	feeTests();
	defaultDiscountTests();
	checkOnTests();
	walletTests();
	discountTests();
	choiceTests();
	tieTests();
	noCartTests();
	searchTests();
	printf("\n%d tests, %d failed\n", testsRun, testsFailed);
	return testsFailed ? 1 : 0;
}
