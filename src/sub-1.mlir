module {
  func.func @main() {
    %0 = subop.get_external "{ \22table\22: \22t\22, \22mapping\22: { \22a$1\22 :\22a\22,\22b$1\22 :\22b\22} }" : !subop.table<[a$1 : !db.nullable<i64>, b$1 : !db.nullable<i64>]>
    %1 = subop.scan %0 : !subop.table<[a$1 : !db.nullable<i64>, b$1 : !db.nullable<i64>]> {a$1 => @t::@a({type = !db.nullable<i64>}), b$1 => @t::@b({type = !db.nullable<i64>})}
    %2 = subop.map %1 computes : [@map::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @t::@a : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %3 = subop.filter %2 all_true [@map::@pred] {selectivity = 1.000000e+00 : f64}
    %4 = subop.map %3 computes : [@map1::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @t::@a : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %5 = subop.filter %4 all_true [@map1::@pred] {selectivity = 1.000000e+00 : f64}
    %6 = subop.get_external "{ \22table\22: \22v\22, \22mapping\22: { \22c$1\22 :\22c\22,\22d$1\22 :\22d\22} }" : !subop.table<[c$1 : !db.nullable<i64>, d$1 : !db.nullable<i64>]>
    %7 = subop.scan %6 : !subop.table<[c$1 : !db.nullable<i64>, d$1 : !db.nullable<i64>]> {c$1 => @v::@c({type = !db.nullable<i64>}), d$1 => @v::@d({type = !db.nullable<i64>})}
    %8 = subop.map %7 computes : [@map2::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @v::@c : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %9 = subop.filter %8 all_true [@map2::@pred] {selectivity = 1.000000e+00 : f64}
    %10 = subop.map %9 computes : [@map3::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @v::@c : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %11 = subop.filter %10 all_true [@map3::@pred] {selectivity = 1.000000e+00 : f64}
    %12 = subop.map %11 computes : [@map4::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @v::@c : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %13 = subop.filter %12 all_true [@map4::@pred] {selectivity = 1.000000e+00 : f64}
    %14 = subop.map %13 computes : [@map5::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @v::@c : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %15 = subop.filter %14 all_true [@map5::@pred] {selectivity = 1.000000e+00 : f64}
    %16 = subop.get_external "{ \22table\22: \22foo\22, \22mapping\22: { \22f1$1\22 :\22f1\22,\22f2$1\22 :\22f2\22} }" : !subop.table<[f1$1 : !db.nullable<i64>, f2$1 : !db.nullable<i64>]>
    %17 = subop.scan %16 : !subop.table<[f1$1 : !db.nullable<i64>, f2$1 : !db.nullable<i64>]> {f1$1 => @foo::@f1({type = !db.nullable<i64>}), f2$1 => @foo::@f2({type = !db.nullable<i64>})}
    %18 = subop.map %17 computes : [@map6::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @foo::@f1 : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %19 = subop.filter %18 all_true [@map6::@pred] {selectivity = 1.000000e+00 : f64}
    %20 = subop.map %19 computes : [@map7::@pred({type = i1})] (%arg0: !tuples.tuple){
      %29 = tuples.getcol %arg0 @foo::@f1 : !db.nullable<i64>
      %30 = db.isnull %29 : <i64>
      %31 = db.not %30 : i1
      tuples.return %31 : i1
    }
    %21 = subop.filter %20 all_true [@map7::@pred] {selectivity = 1.000000e+00 : f64}
    %22 = subop.create !subop.multimap<[member$0 : !db.nullable<i64>], [member$1 : !db.nullable<i64>]>
    subop.insert %15%22  : !subop.multimap<[member$0 : !db.nullable<i64>], [member$1 : !db.nullable<i64>]> {@v::@c => member$0, @v::@d => member$1} eq: ([%arg0],[%arg1]) {
      %29 = db.compare eq %arg0 : !db.nullable<i64>, %arg1 : !db.nullable<i64>
      %30 = db.derive_truth %29 : !db.nullable<i1>
      tuples.return %30 : i1
    }
    %23 = subop.lookup %21%22 [@foo::@f1] : !subop.multimap<[member$0 : !db.nullable<i64>], [member$1 : !db.nullable<i64>]> @lookup::@list({type = !subop.list<!subop.multi_map_entry_ref<<[member$0 : !db.nullable<i64>], [member$1 : !db.nullable<i64>]>>>})eq: ([%arg0],[%arg1]) {
      %29 = db.compare eq %arg0 : !db.nullable<i64>, %arg1 : !db.nullable<i64>
      %30 = db.derive_truth %29 : !db.nullable<i1>
      tuples.return %30 : i1
    }
    %24 = subop.nested_map %23 [@lookup::@list] (%arg0, %arg1) {
      %29 = subop.scan_list %arg1 : !subop.list<!subop.multi_map_entry_ref<<[member$0 : !db.nullable<i64>], [member$1 : !db.nullable<i64>]>>> @lookup1::@entryref({type = !subop.multi_map_entry_ref<<[member$0 : !db.nullable<i64>], [member$1 : !db.nullable<i64>]>>})
      %30 = subop.gather %29 @lookup1::@entryref {member$0 => @v::@c({type = !db.nullable<i64>}), member$1 => @v::@d({type = !db.nullable<i64>})}
      %31 = subop.combine_tuple %30, %arg0
      %32 = subop.map %31 computes : [@map8::@pred({type = i1})] (%arg2: !tuples.tuple){
        %true = arith.constant true
        %34 = db.as_nullable %true : i1 -> <i1>
        %35 = db.derive_truth %34 : !db.nullable<i1>
        tuples.return %35 : i1
      }
      %33 = subop.filter %32 all_true [@map8::@pred]
      tuples.return %33 : !tuples.tuplestream
    }
    %25 = subop.create !subop.multimap<[member$2 : !db.nullable<i64>], [member$3 : !db.nullable<i64>, member$4 : !db.nullable<i64>, member$5 : !db.nullable<i64>]>
    subop.insert %24%25  : !subop.multimap<[member$2 : !db.nullable<i64>], [member$3 : !db.nullable<i64>, member$4 : !db.nullable<i64>, member$5 : !db.nullable<i64>]> {@v::@c => member$2, @v::@d => member$3, @foo::@f1 => member$4, @foo::@f2 => member$5} eq: ([%arg0],[%arg1]) {
      %29 = db.compare eq %arg0 : !db.nullable<i64>, %arg1 : !db.nullable<i64>
      %30 = db.derive_truth %29 : !db.nullable<i1>
      tuples.return %30 : i1
    }
    %26 = subop.lookup %5%25 [@t::@a] : !subop.multimap<[member$2 : !db.nullable<i64>], [member$3 : !db.nullable<i64>, member$4 : !db.nullable<i64>, member$5 : !db.nullable<i64>]> @lookup2::@list({type = !subop.list<!subop.multi_map_entry_ref<<[member$2 : !db.nullable<i64>], [member$3 : !db.nullable<i64>, member$4 : !db.nullable<i64>, member$5 : !db.nullable<i64>]>>>})eq: ([%arg0],[%arg1]) {
      %29 = db.compare eq %arg0 : !db.nullable<i64>, %arg1 : !db.nullable<i64>
      %30 = db.derive_truth %29 : !db.nullable<i1>
      tuples.return %30 : i1
    }
    %27 = subop.nested_map %26 [@lookup2::@list] (%arg0, %arg1) {
      %29 = subop.scan_list %arg1 : !subop.list<!subop.multi_map_entry_ref<<[member$2 : !db.nullable<i64>], [member$3 : !db.nullable<i64>, member$4 : !db.nullable<i64>, member$5 : !db.nullable<i64>]>>> @lookup3::@entryref({type = !subop.multi_map_entry_ref<<[member$2 : !db.nullable<i64>], [member$3 : !db.nullable<i64>, member$4 : !db.nullable<i64>, member$5 : !db.nullable<i64>]>>})
      %30 = subop.gather %29 @lookup3::@entryref {member$2 => @v::@c({type = !db.nullable<i64>}), member$3 => @v::@d({type = !db.nullable<i64>}), member$4 => @foo::@f1({type = !db.nullable<i64>}), member$5 => @foo::@f2({type = !db.nullable<i64>})}
      %31 = subop.combine_tuple %30, %arg0
      %32 = subop.map %31 computes : [@map9::@pred({type = i1})] (%arg2: !tuples.tuple){
        %true = arith.constant true
        %34 = db.as_nullable %true : i1 -> <i1>
        %35 = db.derive_truth %34 : !db.nullable<i1>
        tuples.return %35 : i1
      }
      %33 = subop.filter %32 all_true [@map9::@pred]
      tuples.return %33 : !tuples.tuplestream
    }
    %28 = subop.create_result_table ["a", "b", "c", "d", "f1", "f2"] -> <[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>, f1$0 : !db.nullable<i64>, f2$0 : !db.nullable<i64>]>
    subop.materialize %27 {@t::@a => a$0, @t::@b => b$0, @v::@c => c$0, @v::@d => d$0, @foo::@f1 => f1$0, @foo::@f2 => f2$0}, %28 : !subop.result_table<[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>, f1$0 : !db.nullable<i64>, f2$0 : !db.nullable<i64>]>
    subop.set_result 0 %28 : !subop.result_table<[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>, f1$0 : !db.nullable<i64>, f2$0 : !db.nullable<i64>]>
    return
  }
}