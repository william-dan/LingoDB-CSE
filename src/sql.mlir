module {
  func.func @main() {
    %0 = subop.get_external "{ \22table\22: \22_system_t_v\22, \22mapping\22: { \22a$1\22 :\22a\22,\22b$1\22 :\22b\22,\22c$1\22 :\22c\22,\22d$1\22 :\22d\22} }" : !subop.table<[a$1 : !db.nullable<i64>, b$1 : !db.nullable<i64>, c$1 : !db.nullable<i64>, d$1 : !db.nullable<i64>]> snapshot-0.mlir:3:4
    %1 = subop.scan %0 : !subop.table<[a$1 : !db.nullable<i64>, b$1 : !db.nullable<i64>, c$1 : !db.nullable<i64>, d$1 : !db.nullable<i64>]> {a$1 => @_system_t_v::@a({type = !db.nullable<i64>}), b$1 => @_system_t_v::@b({type = !db.nullable<i64>}), c$1 => @_system_t_v::@c({type = !db.nullable<i64>}), d$1 => @_system_t_v::@d({type = !db.nullable<i64>})} snapshot-0.mlir:3:4
    %2 = subop.create_result_table ["a", "b", "c", "d"] -> <[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>]> snapshot-0.mlir:4:4
    subop.materialize %1 {@_system_t_v::@a => a$0, @_system_t_v::@b => b$0, @_system_t_v::@c => c$0, @_system_t_v::@d => d$0}, %2 : !subop.result_table<[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>]> snapshot-0.mlir:4:4
    subop.set_result 0 %2 : !subop.result_table<[a$0 : !db.nullable<i64>, b$0 : !db.nullable<i64>, c$0 : !db.nullable<i64>, d$0 : !db.nullable<i64>]> snapshot-0.mlir:5:4
    return snapshot-0.mlir:6:4
  } snapshot-0.mlir:2:2
} snapshot-0.mlir:1:0
#loc = snapshot-0.mlir:1:0
#loc1 = snapshot-0.mlir:2:2
#loc2 = snapshot-0.mlir:3:4
#loc3 = snapshot-0.mlir:4:4
#loc4 = snapshot-0.mlir:5:4
#loc5 = snapshot-0.mlir:6:4
