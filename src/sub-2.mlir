module {
  func.func private @_ZN7runtime14RelationHelper21appendTableFromResultENS_8VarLen32EPNS_16ExecutionContextEm(!util.varlen32, !util.ref<i8>, i64) sub-1.mlir:2:2
  func.func private @rt_get_execution_context() -> !util.ref<i8> sub-1.mlir:3:2
  func.func @main() {
    %c0_i64 = arith.constant 0 : i64 sub-1.mlir:18:4
    %0 = relalg.basetable  {meta = "{\22columns\22:[{\22distinct_values\22:3,\22name\22:\22a\22,\22type\22:{\22base\22:\22int\22,\22nullable\22:true,\22props\22:[64]}},{\22distinct_values\22:3,\22name\22:\22b\22,\22type\22:{\22base\22:\22int\22,\22nullable\22:true,\22props\22:[64]}}],\22indices\22:[{\22columns\22:[\22a\22],\22name\22:\22pk_hash\22,\22type\22:0}],\22num_rows\22:3,\22pkey\22:[\22a\22],\22rawSql\22:\22\22,\22sample\22:\22FFFFFFFFA80000001000000000000A000C000600050008000A000000000104000C00000008000800000004000800000004000000020000004400000004000000D4FFFFFF00000102100000001400000004000000000000000100000062000000C4FFFFFF0000000140000000100014000800060007000C00000010001000000000000102100000001C0000000400000000000000010000006100000008000C0008000700080000000000000140000000FFFFFFFFB800000014000000000000000C0016000600050008000C000C0000000003040018000000200000000000000000000A0018000C00040008000A0000005C000000100000000200000000000000000000000400000000000000000000000000000000000000000000000000000010000000000000001000000000000000000000000000000010000000000000001000000000000000000000000200000002000000000000000000000000000000020000000000000000000000000000000100000000000000020000000000000001000000000000000200000000000000FFFFFFFF00000000\22}", table_identifier = "t"} columns: {a => @t::@a({type = !db.nullable<i64>}), b => @t::@b({type = !db.nullable<i64>})} sub-1.mlir:5:4
    %1 = relalg.basetable  {meta = "{\22columns\22:[{\22distinct_values\22:3,\22name\22:\22c\22,\22type\22:{\22base\22:\22int\22,\22nullable\22:true,\22props\22:[64]}},{\22distinct_values\22:3,\22name\22:\22d\22,\22type\22:{\22base\22:\22int\22,\22nullable\22:true,\22props\22:[64]}}],\22indices\22:[{\22columns\22:[\22c\22],\22name\22:\22pk_hash\22,\22type\22:0}],\22num_rows\22:3,\22pkey\22:[\22c\22],\22rawSql\22:\22\22,\22sample\22:\22FFFFFFFFA80000001000000000000A000C000600050008000A000000000104000C00000008000800000004000800000004000000020000004400000004000000D4FFFFFF00000102100000001400000004000000000000000100000064000000C4FFFFFF0000000140000000100014000800060007000C00000010001000000000000102100000001C0000000400000000000000010000006300000008000C0008000700080000000000000140000000FFFFFFFFB800000014000000000000000C0016000600050008000C000C0000000003040018000000200000000000000000000A0018000C00040008000A0000005C000000100000000200000000000000000000000400000000000000000000000000000000000000000000000000000010000000000000001000000000000000000000000000000010000000000000001000000000000000000000000200000002000000000000000000000000000000020000000000000000000000000000000100000000000000020000000000000001000000000000000200000000000000FFFFFFFF00000000\22}", table_identifier = "v"} columns: {c => @v::@c({type = !db.nullable<i64>}), d => @v::@d({type = !db.nullable<i64>})} sub-1.mlir:6:4
    %2 = relalg.selection %0 (%arg0: !tuples.tuple){
      %9 = tuples.getcol %arg0 @t::@a : !db.nullable<i64> sub-1.mlir:8:6
      %10 = db.isnull %9 : <i64> [unknown]
      %11 = db.not %10 : i1 [unknown]
      tuples.return %11 : i1 sub-1.mlir:7:4
    } sub-1.mlir:7:4
    %3 = relalg.selection %1 (%arg0: !tuples.tuple){
      %9 = tuples.getcol %arg0 @v::@c : !db.nullable<i64> sub-1.mlir:9:6
      %10 = db.isnull %9 : <i64> [unknown]
      %11 = db.not %10 : i1 [unknown]
      tuples.return %11 : i1 sub-1.mlir:7:4
    } sub-1.mlir:7:4
    %4 = relalg.crossproduct %2, %3 sub-1.mlir:7:4
    %5 = relalg.selection %4 (%arg0: !tuples.tuple){
      %9 = tuples.getcol %arg0 @t::@a : !db.nullable<i64> sub-1.mlir:8:6
      %10 = tuples.getcol %arg0 @v::@c : !db.nullable<i64> sub-1.mlir:9:6
      %11 = db.compare eq %9 : !db.nullable<i64>, %10 : !db.nullable<i64> sub-1.mlir:10:6
      tuples.return %11 : !db.nullable<i1> sub-1.mlir:7:4
    } sub-1.mlir:7:4
    %6 = relalg.materialize %5 [@t::@a,@t::@b,@v::@c,@v::@d] => ["a", "b", "c", "d"] : !subop.result_table<[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>]> sub-1.mlir:13:4
    %7 = call @rt_get_execution_context() : () -> !util.ref<i8> sub-1.mlir:14:4
    %8 = util.varlen32_create_const "_system_t_v" sub-1.mlir:15:4
    subop.set_result 0 %6 : !subop.result_table<[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>]> sub-1.mlir:17:4
    call @_ZN7runtime14RelationHelper21appendTableFromResultENS_8VarLen32EPNS_16ExecutionContextEm(%8, %7, %c0_i64) : (!util.varlen32, !util.ref<i8>, i64) -> () sub-1.mlir:19:4
    return sub-1.mlir:20:4
  } sub-1.mlir:4:2
} sub-1.mlir:1:0
#loc = sub-1.mlir:1:0
#loc1 = sub-1.mlir:2:2
#loc2 = sub-1.mlir:3:2
#loc3 = sub-1.mlir:4:2
#loc4 = sub-1.mlir:18:4
#loc5 = sub-1.mlir:5:4
#loc6 = sub-1.mlir:6:4
#loc7 = sub-1.mlir:7:4
#loc8 = sub-1.mlir:8:6
#loc9 = [unknown]
#loc10 = sub-1.mlir:9:6
#loc11 = sub-1.mlir:10:6
#loc12 = sub-1.mlir:13:4
#loc13 = sub-1.mlir:14:4
#loc14 = sub-1.mlir:15:4
#loc15 = sub-1.mlir:17:4
#loc16 = sub-1.mlir:19:4
#loc17 = sub-1.mlir:20:4
