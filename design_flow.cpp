/*
  The design ideas behind Olex2, distilled into one file.
  Written with Claude from the Olex2 architecture.
  2026-12-04
*/

/*
  The idea flow, in code.

  Four layers, each knowing only the ones below it:

    4. application  - wires things together, runs commands as text
    3. view         - draws; listens to the model
    2. model        - the domain; fires events, exports commands
    1. foundation   - events, roles, commands (no domain knowledge)

  Read top to bottom. Every section adds one idea; the demo in main()
  shows them working together. Compile: g++ -std=c++11 design_flow.cpp
*/
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

using std::string;

/*============================================================================
  LAYER 1: FOUNDATION
============================================================================*/

/*--- Idea 1: one action, many listeners, in phases ---------------------------
  A sender fires an action. It does not know who listens.
  Listeners get a "before", a "during" and an "after", so each can prepare,
  react or clean up at the right moment.
*/
struct Handler {
  virtual ~Handler() {}
  // sender, data - listeners override only the phases they care about
  virtual void Enter(const void*, const void*) {}
  virtual void Execute(const void*, const void*) {}
  virtual void Exit(const void*, const void*) {}
};

class Action {
  string name;
  std::vector<std::shared_ptr<Handler> > handlers;
  bool enabled = true;
public:
  explicit Action(const string& n) : name(n) {}
  void Add(std::shared_ptr<Handler> h) { handlers.push_back(h); }
  void SetEnabled(bool v) { enabled = v; }
  bool IsEnabled() const { return enabled; }

  void Enter(const void* s, const void* d = 0) {
    if (enabled) for (auto& h : handlers) h->Enter(s, d);
  }
  void Execute(const void* s, const void* d = 0) {
    if (enabled) for (auto& h : handlers) h->Execute(s, d);
  }
  void Exit(const void* s, const void* d = 0) {
    if (enabled) for (auto& h : handlers) h->Exit(s, d);
  }
};

/*--- Idea 2: actions are found by name ---------------------------------------
  Anyone who knows the name can listen - another layer, a plugin, a script.
  No pointer to the sender is ever needed.
*/
class Actions {
  std::map<string, std::unique_ptr<Action> > all;
public:
  Action& New(const string& name) {
    Action* a = new Action(name);
    all[name].reset(a);
    return *a;
  }
  Action* Find(const string& name) {
    auto i = all.find(name);
    return i == all.end() ? 0 : i->second.get();
  }
};

/*--- Idea 3: silence during bulk work -----------------------------------------
  Changing 1000 things should not cause 1000 redraws.
  The lock restores the action only if it was the one that disabled it.
*/
class ActionLock {
  Action* a;
  bool changed = false;
public:
  explicit ActionLock(Action* a) : a(a) {
    if (a && a->IsEnabled()) { a->SetEnabled(false); changed = true; }
  }
  ~ActionLock() { if (changed) a->SetEnabled(true); }
  ActionLock(const ActionLock&) = delete;
  ActionLock& operator=(const ActionLock&) = delete;
};

/*--- Idea 4: point at a role, not at an object --------------------------------
  "The current document" is a role. Documents come and go; the role stays.
  Anything bound to the role keeps working after the object is replaced,
  and nothing ever holds a pointer to something already deleted.
*/
template <class T>
struct Role {
  virtual ~Role() {}
  virtual T* get() const = 0;   // asked at the moment of use, every time
};

/*--- Idea 5: commands with a contract at the boundary ------------------------
  Every command is registered with what it accepts: argument counts and
  preconditions. The dispatcher checks once, at the door. The command body
  can then trust its input and stay short - no checks repeated inside.
*/
enum {
  args0 = 1 << 0, args1 = 1 << 1, args2 = 1 << 2, args3 = 1 << 3,
  needs_document = 1 << 8
};

typedef std::vector<string> Args;

struct Command {
  int contract;
  string help;
  std::function<void(const Args&)> body;
};

class Commands {
  std::map<string, Command> all;
  std::function<bool()> has_document;
public:
  explicit Commands(std::function<bool()> doc_check) : has_document(doc_check) {}

  void Register(const string& name, int contract, const string& help,
    std::function<void(const Args&)> body)
  {
    Command c;
    c.contract = contract;
    c.help = help;
    c.body = body;
    all[name] = c;
  }

  // the only place where input is validated
  bool Run(const string& name, const Args& args) {
    auto i = all.find(name);
    if (i == all.end()) {
      printf("  ! unknown command '%s'\n", name.c_str());
      return false;
    }
    const Command& c = i->second;
    if (args.size() > 3 || !(c.contract & (1 << args.size()))) {
      printf("  ! '%s' rejected: wrong number of arguments - %s\n",
        name.c_str(), c.help.c_str());
      return false;
    }
    if ((c.contract & needs_document) && !has_document()) {
      printf("  ! '%s' rejected: no document loaded\n", name.c_str());
      return false;
    }
    c.body(args);   // past the door, everything is valid
    return true;
  }
};

/*============================================================================
  LAYER 2: MODEL - the domain. Fires events, exports commands.
  It never includes, calls or knows about the view or the application.
============================================================================*/

class Document {
  string name;
  std::vector<string> items;
public:
  Action& OnLoad;
  Action& OnChange;

  Document(Actions& actions, const string& n)
    : name(n),
      OnLoad(*actions.Find("load")),
      OnChange(*actions.Find("change"))
  {}

  const string& Name() const { return name; }
  size_t Count() const { return items.size(); }

  void Load(const std::vector<string>& content) {
    OnLoad.Enter(this);        // listeners: get ready
    items = content;
    OnLoad.Execute(this);      // listeners: react
    OnLoad.Exit(this);         // listeners: rebuild
  }

  void AddItem(const string& item) {
    items.push_back(item);
    OnChange.Execute(this, &item);
  }

  // the model publishes what it can do - upper layers call it by name
  static void Export(Commands& cmds, Role<Document>& doc) {
    cmds.Register("count", args0 | needs_document,
      "count - number of items",
      [&doc](const Args&) {
        // no null check needed: the contract guarantees a document
        printf("  %s has %zu items\n", doc.get()->Name().c_str(),
          doc.get()->Count());
      });
    cmds.Register("add", args1 | args2 | needs_document,
      "add item [item2]",
      [&doc](const Args& a) {
        for (auto& s : a) doc.get()->AddItem(s);
      });
  }
};

/*============================================================================
  LAYER 3: VIEW - listens. The model never knows it exists.
============================================================================*/

class View : public Handler {
public:
  int redraws = 0;
  void Enter(const void*, const void*) override {
    printf("  [view] freeze\n");
  }
  void Execute(const void* sender, const void* data) override {
    redraws++;
    const Document* d = static_cast<const Document*>(sender);
    if (data)
      printf("  [view] redraw %s (+%s)\n", d->Name().c_str(),
        static_cast<const string*>(data)->c_str());
    else
      printf("  [view] redraw %s\n", d->Name().c_str());
  }
  void Exit(const void*, const void*) override {
    printf("  [view] rebuild\n");
  }
};

// a second, unrelated listener - added without touching model or view
class Logger : public Handler {
public:
  void Execute(const void* sender, const void*) override {
    printf("  [log]  %s changed\n",
      static_cast<const Document*>(sender)->Name().c_str());
  }
};

/*============================================================================
  LAYER 4: APPLICATION - owns the current document, wires the layers.
============================================================================*/

class App : public Role<Document> {
  std::unique_ptr<Document> current;
public:
  Actions actions;
  Commands commands;

  App() : commands([this]() { return current.get() != 0; }) {
    actions.New("load");
    actions.New("change");
    Document::Export(commands, *this);   // commands bound to the ROLE
  }

  Document* get() const override { return current.get(); }

  void Open(const string& name, const std::vector<string>& content) {
    current.reset(new Document(actions, name));  // old object is gone
    current->Load(content);
  }
  void Close() { current.reset(); }
};

/*============================================================================
  DEMO
============================================================================*/
int main() {
  App app;

  printf("1. Commands before anything is open - stopped at the door\n");
  app.commands.Run("count", Args());

  printf("\n2. Attach listeners by name - nobody touched the model\n");
  auto view = std::make_shared<View>();
  app.actions.Find("load")->Add(view);
  app.actions.Find("change")->Add(view);
  app.actions.Find("change")->Add(std::make_shared<Logger>());

  printf("\n3. One action, all phases, every listener\n");
  app.Open("first", { "a", "b" });

  printf("\n4. Commands by name, contract checked once\n");
  app.commands.Run("add", { "c" });
  app.commands.Run("count", Args());
  app.commands.Run("add", Args());       // wrong count - rejected at the door

  printf("\n5. Replace the document - the role follows, nothing rewired\n");
  app.Open("second", { "x" });
  app.commands.Run("count", Args());     // same command, new object

  printf("\n6. Bulk work under a lock - silence, then one redraw\n");
  int before = view->redraws;
  {
    ActionLock lock(app.actions.Find("change"));
    for (int i = 0; i < 1000; i++) app.get()->AddItem("bulk");
  }
  app.get()->OnChange.Execute(app.get());   // one notification at the end
  printf("  redraws during bulk work: %d\n", view->redraws - before - 1);
  app.commands.Run("count", Args());

  printf("\n7. Close - the role is empty, commands refuse politely\n");
  app.Close();
  app.commands.Run("count", Args());

  printf("\n8. Headless: the same model and commands, no view at all\n");
  App server;
  server.Open("batch", { "1", "2", "3" });
  server.commands.Run("count", Args());
  return 0;
}
