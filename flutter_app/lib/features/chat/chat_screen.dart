import 'package:material_ui/material_ui.dart';
import 'package:provider/provider.dart';
import '../auth/auth_provider.dart';
import '../auth/user.dart';
import '../profile/profile_screen.dart';
import 'chat_provider.dart';

class ChatScreen extends StatefulWidget {
  const ChatScreen({super.key});
  @override
  State<ChatScreen> createState() => _ChatScreenState();
}

class _ChatScreenState extends State<ChatScreen> {
  final _input = TextEditingController();
  final _inputFocus = FocusNode();
  final _messagesScrollController = ScrollController();
  bool _preservingScrollPosition = false;

  @override
  void initState() {
    super.initState();
    _messagesScrollController.addListener(_loadOlderWhenNeeded);
  }

  void _loadOlderWhenNeeded() {
    if (!_messagesScrollController.hasClients ||
        _preservingScrollPosition ||
        _messagesScrollController.position.pixels <
            _messagesScrollController.position.maxScrollExtent - 120) {
      return;
    }
    final chat = context.read<ChatProvider>();
    if (chat.loadingOlderMessages || !chat.hasOlderMessages) return;
    final previousMaxExtent =
        _messagesScrollController.position.maxScrollExtent;
    _preservingScrollPosition = true;
    chat.loadOlderMessages().whenComplete(() {
      if (!mounted || !_messagesScrollController.hasClients) return;
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (!mounted || !_messagesScrollController.hasClients) return;
        final position = _messagesScrollController.position;
        final addedExtent = position.maxScrollExtent - previousMaxExtent;
        if (addedExtent > 0) {
          position.jumpTo(position.pixels + addedExtent);
        }
        _preservingScrollPosition = false;
      });
    });
  }

  void _send() {
    context.read<ChatProvider>().send(_input.text);
    _input.clear();
    _inputFocus.requestFocus();
  }

  @override
  void dispose() {
    _input.dispose();
    _inputFocus.dispose();
    _messagesScrollController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final chat = context.watch<ChatProvider>();
    final me = context.read<AuthProvider>().user!.id;
    final msgs =
        chat.messages.reversed.toList(); // reversed list: newest at the bottom

    return Scaffold(
      appBar: AppBar(
        title: Row(
          children: [
            CircleAvatar(
              radius: 16,
              backgroundImage: chat.currentUser?.avatarUrl == null
                  ? null
                  : NetworkImage(chat.currentUser!.avatarUrl!),
              child: chat.currentUser?.avatarUrl == null
                  ? Text(
                      (chat.currentUser?.displayName ?? '?')[0].toUpperCase(),
                    )
                  : null,
            ),
            const SizedBox(width: 8),
            Text(chat.currentUser?.displayName ?? 'Direct message'),
          ],
        ),
        actions: [
          IconButton(
            icon: const Icon(Icons.person),
            onPressed: chat.currentUser == null
                ? null
                : () => Navigator.push(
                      context,
                      MaterialPageRoute(
                          builder: (_) =>
                              ProfileScreen(user: chat.currentUser!)),
                    ),
          ),
        ],
      ),
      body: Column(
        children: [
          Expanded(
            child: ListView.builder(
              controller: _messagesScrollController,
              reverse: true,
              padding: const EdgeInsets.all(12),
              itemCount: msgs.length,
              itemBuilder: (_, i) {
                final m = msgs[i];
                final mine = m.userId == me;
                final scheme = Theme.of(context).colorScheme;
                final bubble = Container(
                  margin: const EdgeInsets.symmetric(vertical: 4),
                  padding:
                      const EdgeInsets.symmetric(horizontal: 12, vertical: 8),
                  constraints: const BoxConstraints(maxWidth: 420),
                  decoration: BoxDecoration(
                    color: mine
                        ? scheme.primaryContainer
                        : scheme.surfaceContainerHighest,
                    borderRadius: BorderRadius.circular(12),
                  ),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      if (!mine)
                        InkWell(
                          onTap: () => Navigator.push(
                            context,
                            MaterialPageRoute(
                              builder: (_) => ProfileScreen(
                                user: User(
                                  id: m.userId,
                                  username: m.username,
                                  displayName: m.displayName,
                                  avatarUrl: m.avatarUrl,
                                ),
                              ),
                            ),
                          ),
                          child: Text(m.displayName,
                              style: Theme.of(context).textTheme.labelSmall),
                        ),
                      Text(m.content),
                      if (mine)
                        Align(
                          alignment: Alignment.centerRight,
                          child: Text(
                            m.status,
                            style: Theme.of(context).textTheme.labelSmall,
                          ),
                        ),
                    ],
                  ),
                );
                return Align(
                  alignment:
                      mine ? Alignment.centerRight : Alignment.centerLeft,
                  child: mine
                      ? bubble
                      : Row(
                          mainAxisSize: MainAxisSize.min,
                          crossAxisAlignment: CrossAxisAlignment.end,
                          children: [
                            CircleAvatar(
                              radius: 16,
                              backgroundImage: m.avatarUrl == null
                                  ? null
                                  : NetworkImage(m.avatarUrl!),
                              child: m.avatarUrl == null
                                  ? Text(m.displayName[0].toUpperCase())
                                  : null,
                            ),
                            const SizedBox(width: 8),
                            bubble,
                          ],
                        ),
                );
              },
            ),
          ),
          SafeArea(
            child: Padding(
              padding: const EdgeInsets.fromLTRB(12, 4, 12, 8),
              child: Row(
                children: [
                  Expanded(
                    child: TextField(
                      controller: _input,
                      focusNode: _inputFocus,
                      onSubmitted: (_) => _send(),
                      decoration: const InputDecoration(
                          hintText: 'Message', border: OutlineInputBorder()),
                    ),
                  ),
                  const SizedBox(width: 8),
                  IconButton.filled(
                      onPressed: _send, icon: const Icon(Icons.send)),
                ],
              ),
            ),
          ),
        ],
      ),
    );
  }
}
