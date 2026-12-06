function assert(cond, msg) {
  if (!cond) {
    throw new Error("FAIL: " + msg);
  }
}

let log = [];

// 1. Microtask ordering vs synchronous code
log.push("sync1");
Promise.resolve(1).then(v => {
  log.push("p1:" + v);
  return v + 1;
}).then(v => {
  log.push("p2:" + v);
});
queueMicrotask(() => {
  log.push("qm1");
});
log.push("sync2");

// 2. Constructor, error catching, catch, finally
let pErr = new Promise((resolve, reject) => {
  throw new Error("boom");
}).catch(e => {
  log.push("caught:" + e.message);
  return "recovered";
}).finally(() => {
  log.push("finally1");
}).then(v => {
  log.push("afterFinally:" + v);
});

// 3. Thenable assimilation
let thenable = {
  then: function(res, rej) {
    res(42);
  }
};
Promise.resolve(thenable).then(v => {
  log.push("thenable:" + v);
});

// 4. Static combinators: all, race, allSettled, any
Promise.all([Promise.resolve(1), 2, Promise.resolve(3)]).then(arr => {
  assert(arr.length === 3 && arr[0] === 1 && arr[1] === 2 && arr[2] === 3, "Promise.all");
  log.push("all_ok");
});

Promise.race([new Promise(() => {}), Promise.resolve("fast")]).then(v => {
  assert(v === "fast", "Promise.race");
  log.push("race_ok");
});

Promise.allSettled([Promise.resolve("a"), Promise.reject("b")]).then(res => {
  assert(res.length === 2, "allSettled length");
  assert(res[0].status === "fulfilled" && res[0].value === "a", "allSettled[0]");
  assert(res[1].status === "rejected" && res[1].reason === "b", "allSettled[1]");
  log.push("allSettled_ok");
});

Promise.any([Promise.reject("e1"), Promise.resolve("win")]).then(v => {
  assert(v === "win", "Promise.any");
  log.push("any_ok");
});

Promise.any([Promise.reject("e1"), Promise.reject("e2")]).catch(err => {
  log.push("any_reject_ok");
});

// Note: xpcshell drains microtasks right after script execution,
// so we verify synchronous ordering first and print a marker in a final microtask.
assert(log[0] === "sync1" && log[1] === "sync2", "sync ran before microtasks");

pErr.then(() => {
  Promise.resolve().then(() => {
    try {
      assert(log.indexOf("p1:1") < log.indexOf("p2:2"), "p1 before p2");
      assert(log.indexOf("p1:1") < log.indexOf("qm1"), "FIFO microtask order");
      assert(log.indexOf("caught:boom") !== -1, "executor throw caught");
      assert(log.indexOf("finally1") < log.indexOf("afterFinally:recovered"), "finally preserves value");
      assert(log.indexOf("thenable:42") !== -1, "thenable assimilated");
      assert(log.indexOf("all_ok") !== -1, "Promise.all ran");
      assert(log.indexOf("race_ok") !== -1, "Promise.race ran");
      assert(log.indexOf("allSettled_ok") !== -1, "Promise.allSettled ran");
      assert(log.indexOf("any_ok") !== -1, "Promise.any ran");
      assert(log.indexOf("any_reject_ok") !== -1, "Promise.any all-reject ran");
      print("ALL_PASS_089");
      print("PASS: ALL_PASS_089");
    } catch (e) {
      print("ERR: " + e.message + " | LOG=" + log.join(","));
      throw e;
    }
  });
});
