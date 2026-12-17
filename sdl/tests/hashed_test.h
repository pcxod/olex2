/******************************************************************************
* Copyright (c) 2004-2011 O. Dolomanov, OlexSys                               *
*                                                                             *
* This file is part of the OlexSys Development Framework.                     *
*                                                                             *
* This source file is distributed under the terms of the licence located in   *
* the root folder.                                                            *
******************************************************************************/

#include "ehashed.h"
#include "encodings.h"
#include "etime.h"
#include "ebtree.h"
#include "estopwatch.h"
#include <set>

namespace test {

  void basic_set_test(OlxTests& t) {
    typedef TEHashSet<olxstr, olxstrComparator<false> > set_t;
    set_t test;
    olxstr test_set[4] = {
    "1",
    "2",
    "hello",
    "test" };
    for (size_t i = 0; i < 4; i++) {
      test.Add(test_set[i]);
    }
    for (size_t i = 0; i < 4; i++) {
      if (!test.Contains(test_set[i])) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }
    if (!test.Remove(test_set[2])) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }
    set_t::BasketIterator itr = test.IterateBaskets();
    set_t::basket_t* b;
    size_t cnt = 0;
    while ((b = itr.Next()) != 0) {
      cnt += b->Count();
    }
    if (cnt != 3) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    set_t::FullIterator fitr = test.Iterate();
    while (fitr.HasNext()) {
      TBasicApp::NewLogEntry() << fitr.Next();
    }
    if (hash_float_str(10.0L) != hash_float_str(10.0)) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }
    if (hash_float_str(10.0f) != hash_float_str(10.0)) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }
    if (hash_float_str(10UL) != hash_float_str(10.0)) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }
  }
  //...........................................................................................
  void basic_dict_test(OlxTests& t) {
    TEHashMap<olxstr, olxstr, olxstrComparator<true> > test;
    olxstr test_set[4] = {
    "1",
    "2",
    "hello",
    "test" };
    for (size_t i = 0; i < 4; i++) {
      test.Add(test_set[i], test_set[i]);
    }
    for (size_t i = 0; i < 4; i++) {
      if (!test.Contains(test_set[i])) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }
  }
  //...........................................................................................
  olxstr rnd_str_85(size_t max_l = 128) {
    const char* b85 = encoding::data::base85();
    size_t l = (size_t)rand() % max_l;
    olxstr rv(olx_reserve(l));
    for (size_t i = 0; i < l; i++) {
      rv << b85[rand() % 85];
    }
    return olxstr("my bad start") << rv;
    //return rv;
  }
  void perf_test(OlxTests& t) {
    size_t max_str_c = 50000;
    bool test_binary = max_str_c < 1000000; // takes too long with > 1m recs
    TStrList strings(max_str_c);
    for (size_t i = 0; i < max_str_c; i++) {
      strings[i] = rnd_str_85(256);
    }

    olxstr_set<> binary_set(olx_reserve(test_binary ? max_str_c : 1));
    typedef TEHashSet<olxstr, olxstrComparator<false>, 16, 4> set_t;
    typedef TEHashTreeSet<olxstr, olxstrComparator<false>, 16, 4> hbt_t;

    typedef AVLTreeEntry<TreeSetEntry<olxstr> > avlt_entry_t;
    typedef AVLTree<avlt_entry_t, olxstrComparator<false> > bt_t;

    typedef RBTreeEntry<TreeSetEntry<olxstr> > rb_entry_t;
    typedef RBTree<rb_entry_t, olxstrComparator<false> > rbt_t;

    std::set<olxstr> std_set;
    bt_t bt;
    rbt_t rbt;
    set_t hash_set;
    hbt_t hbt;
    olxstr ns = "do you have me??";
    TStopWatch sw(__FUNC__);
    sw.start("Binary set building");
    if (test_binary) {
      for (size_t i = 0; i < max_str_c; i++) {
        binary_set.Add(strings[i]);
      }
    }
    sw.start("std::set building");
    for (size_t i = 0; i < max_str_c; i++) {
      std_set.insert(strings[i]);
    }
    sw.start("Hash set building");
    for (size_t i = 0; i < max_str_c; i++) {
      hash_set.Add(strings[i]);
    }
    sw.start("AVL binary tree building");
    for (size_t i = 0; i < max_str_c; i++) {
      bt.Add(bt_t::value_t(strings[i]));
    }
    sw.start("RB binary tree building");
    for (size_t i = 0; i < max_str_c; i++) {
      rbt.Add(bt_t::value_t(strings[i]));
    }

    sw.start("Hash binary tree building");
    for (size_t i = 0; i < max_str_c; i++) {
      hbt.Add(strings[i]);
    }

    sw.start("Binary set contains");
    if (test_binary) {
      for (size_t i = 0; i < max_str_c; i++) {
        if (!binary_set.Contains(strings[i])) {
          throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
        }
      }
      if (binary_set.Contains(ns)) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }

    sw.start("std::set contains");
    for (size_t i = 0; i < max_str_c; i++) {
      if (std_set.find(strings[i]) == std_set.end()) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }
    if (std_set.find(ns) != std_set.end()) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("Hash set contains");
    for (size_t i = 0; i < max_str_c; i++) {
      if (!hash_set.Contains(strings[i])) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }
    if (hash_set.Contains(ns)) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("AVL binary tree contains");
    for (size_t i = 0; i < max_str_c; i++) {
      if (!bt.Contains(strings[i])) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }
    if (bt.Contains(ns)) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("AVL tree to linked list and check the list is sorted");
    typedef TLinkedList<bt_t::val_t> ll_t;
    bt_t::ValueIterator itr = bt.GetValueIterator();
    while (itr.HasNext()) {
      const olxstr& s = itr.Next();
      if (itr.HasNext()) {
        if (s.Compare(itr.Lookup()) <= 0) {
          throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
        }
      }
    }

    sw.start("RB binary tree contains");
    for (size_t i = 0; i < max_str_c; i++) {
      if (!rbt.Contains(strings[i])) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }
    if (rbt.Contains(ns)) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("Hash binary tree contains");
    for (size_t i = 0; i < max_str_c; i++) {
      if (!hbt.Contains(strings[i])) {
        throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
      }
    }
    if (hbt.Contains(ns)) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("Hash binary tree iteration");
    hbt_t::iterator_t full_itr = hbt.iterate();
    size_t full_cnt = 0;
    while (full_itr->HasNext()) {
      const hbt_t::value_t& v = full_itr->Next();
      full_cnt++;
    }
    if (full_cnt != bt.Count()) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("AVL binary tree remove");
    for (size_t i = 0; i < max_str_c; i++) {
      bt.Remove(strings[i]);
    }
    if (bt.Count() != 0) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("RB binary tree remove");
    for (size_t i = 0; i < max_str_c; i++) {
      rbt.Remove(strings[i]);
    }
    if (rbt.Count() != 0) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }

    sw.start("Hash binary tree remove");
    for (size_t i = 0; i < max_str_c; i++) {
      hbt.Remove(strings[i]);
    }
    // was checking rbt here - hbt.Count() was never verified
    if (hbt.Count() != 0) {
      throw TFunctionFailedException(__OlxSourceInfo, "unexpected");
    }
    sw.stop();

    olx_pdict<size_t, size_t> stats = hash_set.get_stats();
    TArrayList<olx_pair_t<size_t, size_t> > rv_stats(stats.Count());
    for (size_t i = 0; i < stats.Count(); i++) {
      //TBasicApp::NewLogEntry() << stats.GetKey(i) << " -> " << stats.GetValue(i);
      rv_stats[i].a = stats.GetValue(i);
      rv_stats[i].b = stats.GetKey(i);
    }
    QuickSorter::Sort(rv_stats,
      ReverseComparator::Make(
        ComplexComparator::Make(
          FunctionAccessor::MakeConst(&olx_pair_t<size_t, size_t>::GetA),
          TPrimitiveComparator())));

    for (size_t i = 0; i < olx_min(10, rv_stats.Count()); i++) {
      TBasicApp::NewLogEntry() << rv_stats[i].a << " -> " << rv_stats[i].b;
    }
  }
  //...........................................................................................
  static void check(bool condition, const char* what) {
    if (!condition) {
      throw TFunctionFailedException(__OlxSourceInfo, what);
    }
  }
  //...........................................................................................
  // Count() must start at 0 (release builds too) and be reset by Clear()
  void hash_count_test(OlxTests& t) {
    TEHashSet<olxstr, olxstrComparator<false> > hs;
    check(hs.Count() == 0, "hash set: initial Count() != 0");
    hs.Add(olxstr("a"));
    hs.Add(olxstr("b"));
    hs.Add(olxstr("a"));  // duplicate - must not be counted
    check(hs.Count() == 2, "hash set: Count() after Add");
    check(hs.Remove(olxstr("a")), "hash set: Remove existing");
    check(!hs.Remove(olxstr("zz")), "hash set: Remove missing");
    check(hs.Count() == 1, "hash set: Count() after Remove");
    hs.Clear();
    check(hs.Count() == 0, "hash set: Count() after Clear()");
    check(!hs.Contains(olxstr("b")), "hash set: Contains after Clear()");
    hs.Add(olxstr("c"));
    check(hs.Count() == 1 && hs.Contains(olxstr("c")),
      "hash set: reuse after Clear()");
  }
  //...........................................................................................
  // set algebra, including the aliasing cases (a op a)
  void set_ops_test(OlxTests& t) {
    olx_pset<int> a, b;
    a << 1 << 2 << 3 << 4;
    b << 3 << 4 << 5;

    olx_pset<int> u = a + b;
    check(u.Count() == 5, "set: union");
    olx_pset<int> in = a & b;
    check(in.Count() == 2 && in.Contains(3) && in.Contains(4),
      "set: intersection");
    olx_pset<int> d = a - b;
    check(d.Count() == 2 && d.Contains(1) && d.Contains(2), "set: difference");

    olx_pset<int> c = a;
    c -= b;
    check(c.Count() == 2 && c.Contains(1) && c.Contains(2), "set: -=");
    check(a.Count() == 4, "set: -= must not touch the source");

    // aliasing
    olx_pset<int> self_inter = a & a;
    check(self_inter.Count() == 4, "set: a & a");
    olx_pset<int> self_diff = a - a;
    check(self_diff.IsEmpty(), "set: a - a");
    c = a;
    c += c;
    check(c.Count() == 4, "set: a += a");
    c -= c;
    check(c.IsEmpty(), "set: a -= a");
  }
  //...........................................................................................
  /* map deletion - removes keys in an order that hits nodes with two
  children and the root; every remaining key must keep its own value
  */
  template <class tree_t>
  void check_map_delete(const char* name) {
    typedef TreeMapEntry<int, int> me_t;
    const int n = 1000;
    tree_t tree;
    for (int i = 0; i < n; i++) {
      tree.Add(me_t(i, i * 10));
    }
    check(tree.Count() == (size_t)n, name);
    // remove the root first - it always has two children here
    int root_key = tree.GetRoot()->value.key;
    check(tree.Remove(root_key), name);
    size_t removed = 1;
    for (int i = 0; i < n; i += 3) {
      if (i == root_key) {
        continue;
      }
      check(tree.Remove(i), name);
      removed++;
    }
    check(tree.Count() == (size_t)n - removed, name);
    for (int i = 0; i < n; i++) {
      bool gone = (i == root_key || i % 3 == 0);
      typename tree_t::entry_t* e = tree.Find(i);
      if (gone) {
        check(e == 0, name);
      }
      else {
        check(e != 0, name);
        check(e->value.key == i, name);
        check(e->get_value() == i * 10, name);  // value must follow its key
      }
    }
    // the rest, then the tree must be empty
    for (int i = 0; i < n; i++) {
      tree.Remove(i);
    }
    check(tree.Count() == 0 && tree.GetRoot() == 0, name);
  }

  void tree_map_delete_test(OlxTests& t) {
    typedef TreeMapEntry<int, int> me_t;
    check_map_delete<RBTree<RBTreeEntry<me_t>, TPrimitiveComparator> >(
      "RB map: value after delete");
    check_map_delete<AVLTree<AVLTreeEntry<me_t>, TPrimitiveComparator> >(
      "AVL map: value after delete");
  }
  //...........................................................................................
  /* multimap (Ex) deletion - each key has two values; deleting other nodes
  must not move, lose or free the duplicate chains of the remaining keys
  */
  template <class tree_t>
  void check_multimap_delete(const char* name) {
    typedef TreeMapEntry<int, int> me_t;
    const int n = 500;
    tree_t tree;
    for (int i = 0; i < n; i++) {
      tree.Add(me_t(i, i * 10));
      tree.Add(me_t(i, i * 10 + 1));
    }
    check(tree.Count() == (size_t)(2 * n), name);
    int root_key = tree.GetRoot()->value.key;
    tree.Remove(root_key);
    size_t removed = 1;
    for (int i = 0; i < n; i += 3) {
      if (i != root_key) {
        tree.Remove(i);
        removed++;
      }
    }
    check(tree.Count() == 2 * ((size_t)n - removed), name);
    for (int i = 0; i < n; i++) {
      if (i == root_key || i % 3 == 0) {
        check(tree.Find(i) == 0, name);
        continue;
      }
      typename tree_t::entry_t* e = tree.Find(i);
      check(e != 0, name);
      check(e->Count() == 2, name);
      // collect the values: the main one plus the duplicate chain
      olx_pset<int> vals;
      vals.Add(e->get_value());
      IIterator<int>* itr = e->iterate();
      if (itr != 0) {
        while (itr->HasNext()) {
          vals.Add(itr->Next());
        }
        delete itr;
      }
      check(vals.Count() == 2 && vals.Contains(i * 10) &&
        vals.Contains(i * 10 + 1), name);
    }
  }

  void tree_multimap_delete_test(OlxTests& t) {
    typedef TreeMapEntry<int, int> me_t;
    check_multimap_delete<RBTree<RBTreeEntryEx<me_t>, TPrimitiveComparator> >(
      "RB multimap: duplicates after delete");
    check_multimap_delete<AVLTree<AVLTreeEntryEx<me_t>, TPrimitiveComparator> >(
      "AVL multimap: duplicates after delete");
  }
  //...........................................................................................
  void HashedTests(OlxTests& t) {
    t.Add(&basic_set_test)
      .Add(&basic_dict_test)
      .Add(&hash_count_test)
      .Add(&set_ops_test)
      .Add(&tree_map_delete_test)
      .Add(&tree_multimap_delete_test)
      .Add(&perf_test);
  }
};  //namespace test